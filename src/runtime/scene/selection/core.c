#include "core.h"

#include <cglm/util.h>
#include <cglm/vec3.h>
#include <emscripten/html5.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "./filter.h"
#include "backend/registry.h"
#include "emscripten/em_types.h"
#include "runtime/input/core.h"
#include "runtime/mesh/core.h"
#include "runtime/mesh/ref_list.h"
#include "runtime/scene/core.h"
#include "target_list.h"
#include "utils/dyli.h"
#include "utils/vector/vec3_list.h"

/**
   Initialize the selection functionality on the scene main camera, meaning
   when a mesh is clicked, it displays the transform gizmo.

   Define selection rules for each selection lists (mesh or shader-based
   highlight). Configure the included and exclude the mesh reference lists from
   the scene to know which objects can be selected.

   Note that both selection lists mutually exclude each others so they do not
   interfere.
 */
void scene_selection_init(SceneSelection *selection) {

  // GLUEME scene_selection_config(scene); use selection_system
  // create filters source list
  for (SceneSelectionType i = 0; i < SCENE_SELECTION_TYPE_COUNT; i++) {
    SceneSelectionFilter *filter = &selection->filters[i];

    // init active list
    mesh_ref_list_create(&filter->meshes, MESH_REF_LIST_CAPACITY);

    // init target list
    scene_selection_target_list_create(&filter->targets,
                                       MESH_REF_LIST_CAPACITY);

    DYLI_CREATE(&filter->selection, MESH_REF_LIST_CAPACITY,
                sizeof(SceneSelectionObject), "Scene Selection Object List");
  }
}

/**
   Get the average position of all selected mesh in all filters.
 */
void scene_selection_average_position(SceneSelection *selection, vec3 *dest) {

  glm_vec3_zero(*dest);

  uint8_t denom = 0;

  for (SceneSelectionType i = 0; i < SCENE_SELECTION_TYPE_COUNT; i++) {
    SceneSelectionFilter *filter = &selection->filters[i];
    vec3 filter_avg;
    glm_vec3_zero(filter_avg);

    for (size_t j = 0; j < filter->selection.count; j++) {
      SceneSelectionObject *object = &filter->selection.entries[j];
      glm_vec3_add(object->mesh->position, filter_avg, filter_avg);
    }
    glm_vec3_scale(filter_avg, 1.0f / glm_max(filter->selection.count, 1),
                   filter_avg);

    glm_vec3_add(*dest, filter_avg, *dest);

    if (filter->selection.count > 0)
      denom++;
  }

  glm_vec3_scale(*dest, 1.0f / glm_max(denom, 1), *dest);
}

size_t scene_selection_count(SceneSelection *selection) {
  size_t count = 0;
  for (SceneSelectionType i = 0; i < SCENE_SELECTION_TYPE_COUNT; i++)
    count += selection->filters[i].selection.count;

  return count;
}

/**
   Empty each filter's selection
 */
void scene_selection_empty(SceneSelection *selection) {

  for (SceneSelectionType i = 0; i < SCENE_SELECTION_TYPE_COUNT; i++) {
    SceneSelectionFilter *filter = &selection->filters[i];
    scene_selection_filter_set_all_inactive(filter);
  }
}

/**
   Select all objects in each filters and update their highlight callbacks
 */
void scene_selection_all(SceneSelection *selection) {
  for (SceneSelectionType i = 0; i < SCENE_SELECTION_TYPE_COUNT; i++) {
    SceneSelectionFilter *filter = &selection->filters[i];
    scene_selection_filter_set_all_active(filter);
  }
}

/**
   Map Gizmo mode to mesh get attributes to apply correct transformation based
   in gizmo mode (trans/rot/scale).

   Used in the selection events when we need to cache the mesh attribute
   (loc/rot/scale) depending on the gizmo mode.
 */
static const mesh_get_transform_attribute mesh_transform_attribute[] = {
    [GizmoMode_Position] = mesh_get_position,
    [GizmoMode_Rotation] = mesh_get_rotation_euler,
    [GizmoMode_Scale] = mesh_get_scale,
};

/**
  Cache all meshes initial attribute based on gizmo mode (pos/rot/scale)
 */
void scene_selection_cache_initial_attributes(SceneSelection *selection,
                                              const GizmoMode mode) {

  for (size_t i = 0; i < SCENE_SELECTION_TYPE_COUNT; i++) {

    SceneSelectionFilter *filter = &selection->filters[i];

    for (size_t j = 0; j < filter->selection.count; j++) {
      SceneSelectionObject *object = &filter->selection.entries[j];
      vec3 attribute;
      mesh_transform_attribute[mode](object->mesh, attribute);
      glm_vec3_copy(attribute, object->initial_attribute);
    }
  }
}

/**
   Search if a mesh belong to a scene selection filter.
   Returns the target filter or NULL if not found.
 */
SceneSelectionFilter *
scene_selection_find_filter_of_mesh(SceneSelection *selection, Mesh *mesh,
                                    bool *selected, size_t *filter_index) {

  for (size_t i = 0; i < SCENE_SELECTION_TYPE_COUNT; i++) {
    SceneSelectionFilter *filter = &selection->filters[i];

    // first search in selected meshes (usually shorter)
    for (size_t j = 0; j < filter->selection.count; j++) {
      if (filter->selection.entries[j].mesh == mesh) {

        if (selected)
          *selected = true;

        if (filter_index)
          *filter_index = i;

        return filter;
      }
    }

    // then seach in wider mesh list if not found in selection
    if (mesh_ref_list_find(&filter->meshes, mesh, NULL)) {

      if (selected)
        *selected = false;

      if (filter_index)
        *filter_index = i;

      return filter;
    }
  }

  return NULL;
}

/**
  Empty all meshes initial attribute based on gizmo mode (pos/rot/scale)
 */
void scene_selection_clear_initial_attributes(SceneSelection *selection) {
  for (SceneSelectionType i = 0; i < SCENE_SELECTION_TYPE_COUNT; i++)
    for (size_t j = 0; j < selection->filters[i].selection.count; j++)
      glm_vec3_zero(
          selection->filters[i].selection.entries[j].initial_attribute);
}

/**
   Add a mesh to a specific selection pipeline (= type).
   Each type/pipeline has its own highlight and transform callback.
   Currently we defined 3 types:
   - Mesh Shadow
   - Mesh
   - Scene Editor Objects (SEM)
 */
void scene_selection_register_mesh(SceneSelection *selection, Mesh *mesh,
                                   reg_id_t target,
                                   const SceneSelectionType type) {

  // already exists
  if (mesh_ref_list_find(&selection->filters[type].meshes, mesh, NULL) != NULL)
    return;

  // insert mesh to selection meshes
  mesh_ref_list_insert(&selection->filters[type].meshes, mesh);

  // push target id
  SceneSelectionTargetList *target_list = &selection->filters[type].targets;
  scene_selection_target_list_insert(target_list, target);
}

void scene_selection_unregister_mesh(SceneSelection *selection, Mesh *mesh,
                                     const SceneSelectionType type) {

  size_t index;
  mesh_ref_list_find(&selection->filters[type].meshes, mesh, &index);

  if (index == DYLI_INVALID_INDEX) // ERRHANDLE
    return;

  mesh_ref_list_remove_at_index(&selection->filters[type].meshes, index);

  SceneSelectionTargetList *target_list = &selection->filters[type].targets;
  scene_selection_target_remove_at_index(target_list, index);
}

void scene_selection_register_mesh_ref_list(SceneSelection *selection,
                                            MeshRefList *list, reg_id_t target,
                                            const SceneSelectionType type) {
  for (size_t i = 0; i < list->count; i++)
    scene_selection_register_mesh(selection, list->entries[i], target, type);
}

/*
  Find the mesh filter and insert it into the drawn liset
 */
void scene_selection_enable_mesh(SceneSelection *selection, Mesh *mesh) {}
void scene_selection_disable_mesh(SceneSelection *selection, Mesh *mesh) {}
