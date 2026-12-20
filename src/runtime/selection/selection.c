#include "selection.h"

#include <cglm/util.h>
#include <cglm/vec3.h>
#include <emscripten/html5.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "./filter.h"
#include "backend/registry.h"
#include "emscripten/em_types.h"
#include "runtime/input/input.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/ref_list.h"
#include "target_list.h"
#include "utils/dyli.h"
#include "utils/vector/vec3_list.h"

// editor side (only used when the manager has its descriptor)
#include "events.h"
#include "runtime/helper/helper.h"
#include "runtime/material/uniform.h"
#include "runtime/mesh/material.h"
#include "runtime/scene/mesh_query.h"
#include "runtime/systems/mesh_route_system.h"
#include "utils/color.h"

static void selection_highlight_mesh(SelectionManager *, SelectionObjectList *);
static void selection_highlight_helper(SelectionManager *,
                                       SelectionObjectList *);

typedef void (*selection_highlight_callback)(SelectionManager *,
                                             SelectionObjectList *);

// clang-format off
static const selection_highlight_callback highlight_callbacks[] = {
    [SelectionType_Mesh] = selection_highlight_mesh,
    [SelectionType_MeshShadow] = selection_highlight_mesh,
    [SelectionType_Helper] = selection_highlight_helper,
};
// clang-format on

/**
   Create the selection filters (one per SelectionType). Each filter holds the
   meshes that can be selected (+ their target id) and the current selection.
   Filters mutually exclude each other.

   With a descriptor, also keep its pointers and register the mouse/key events.
 */
void selection_manager_init(SelectionManager *selection,
                            const SelectionManagerDescriptor *desc) {

  selection->scene = NULL;
  selection->renderer = NULL;
  selection->gizmo = NULL;
  selection->helpers = NULL;
  selection->materials = NULL;
  selection->ubo = NULL;

  // create filters source list
  for (SelectionType i = 0; i < SELECTION_TYPE_COUNT; i++) {
    SelectionFilter *filter = &selection->filters[i];

    // init active list
    mesh_ref_list_create(&filter->meshes, MESH_REF_LIST_CAPACITY);

    // init target list
    selection_target_list_create(&filter->targets, MESH_REF_LIST_CAPACITY);

    DYLI_CREATE(&filter->selection, MESH_REF_LIST_CAPACITY,
                sizeof(SelectionObject), "Selection Object List");
  }

  if (desc == NULL)
    return; // data only

  selection->scene = desc->scene;
  selection->renderer = desc->renderer;
  selection->gizmo = desc->gizmo;
  selection->helpers = desc->helpers;
  selection->materials = desc->materials;
  selection->ubo = desc->ubo;

  // gizmo raycast targets the handles of the active mode (entry 0 is swapped
  // by selection_manager_set_gizmo_mode)
  mesh_ref_list_array_create(&selection->gizmo_raycast);
  mesh_ref_list_array_insert(
      &selection->gizmo_raycast,
      &selection->gizmo->interactive_handles[selection->gizmo->mode]);

  selection_events_register(selection);
}

void selection_manager_set_scene(SelectionManager *selection, Scene *scene) {

  if (selection->scene == NULL || selection->scene == scene)
    return;

  // events are bound to the scene (camera raycasts, owner id)
  selection_events_unregister(selection);
  selection_manager_empty(selection);
  selection->scene = scene;
  selection_events_register(selection);
}

void selection_manager_destroy(SelectionManager *selection) {

  if (selection->scene)
    selection_events_unregister(selection);

  for (SelectionType i = 0; i < SELECTION_TYPE_COUNT; i++) {
    SelectionFilter *filter = &selection->filters[i];
    mesh_ref_list_free(&filter->meshes);
    selection_target_list_free(&filter->targets);
    DYLI_FREE(&filter->selection);
  }
}

/**
   Get the average position of all selected mesh in all filters.
 */
void selection_manager_average_position(SelectionManager *selection,
                                        vec3 *dest) {

  glm_vec3_zero(*dest);

  uint8_t denom = 0;

  for (SelectionType i = 0; i < SELECTION_TYPE_COUNT; i++) {
    SelectionFilter *filter = &selection->filters[i];
    vec3 filter_avg;
    glm_vec3_zero(filter_avg);

    for (size_t j = 0; j < filter->selection.count; j++) {
      SelectionObject *object = &filter->selection.entries[j];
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

size_t selection_manager_count(SelectionManager *selection) {
  size_t count = 0;
  for (SelectionType i = 0; i < SELECTION_TYPE_COUNT; i++)
    count += selection->filters[i].selection.count;

  return count;
}

/**
   Empty each filter's selection
 */
void selection_manager_empty(SelectionManager *selection) {

  for (SelectionType i = 0; i < SELECTION_TYPE_COUNT; i++) {
    SelectionFilter *filter = &selection->filters[i];
    selection_filter_set_all_inactive(filter);
  }
}

/**
   Select all objects in each filters and update their highlight callbacks
 */
void selection_manager_all(SelectionManager *selection) {
  for (SelectionType i = 0; i < SELECTION_TYPE_COUNT; i++) {
    SelectionFilter *filter = &selection->filters[i];
    selection_filter_set_all_active(filter);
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
void selection_manager_cache_initial_attributes(SelectionManager *selection,
                                                const GizmoMode mode) {

  for (size_t i = 0; i < SELECTION_TYPE_COUNT; i++) {

    SelectionFilter *filter = &selection->filters[i];

    for (size_t j = 0; j < filter->selection.count; j++) {
      SelectionObject *object = &filter->selection.entries[j];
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
SelectionFilter *
selection_manager_find_filter_of_mesh(SelectionManager *selection, Mesh *mesh,
                                      bool *selected, size_t *filter_index) {

  for (size_t i = 0; i < SELECTION_TYPE_COUNT; i++) {
    SelectionFilter *filter = &selection->filters[i];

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
void selection_manager_clear_initial_attributes(SelectionManager *selection) {
  for (SelectionType i = 0; i < SELECTION_TYPE_COUNT; i++)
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
   - Helper (registered under the helper id)
 */
void selection_manager_register_mesh(SelectionManager *selection, Mesh *mesh,
                                     reg_id_t target,
                                     const SelectionType type) {

  // already exists
  if (mesh_ref_list_find(&selection->filters[type].meshes, mesh, NULL) != NULL)
    return;

  // insert mesh to selection meshes
  mesh_ref_list_insert(&selection->filters[type].meshes, mesh);

  // push target id
  SelectionTargetList *target_list = &selection->filters[type].targets;
  selection_target_list_insert(target_list, target);
}

void selection_manager_unregister_mesh(SelectionManager *selection, Mesh *mesh,
                                       const SelectionType type) {

  size_t index = DYLI_INVALID_INDEX;
  mesh_ref_list_find(&selection->filters[type].meshes, mesh, &index);

  if (index == DYLI_INVALID_INDEX) // ERRHANDLE
    return;

  mesh_ref_list_remove_at_index(&selection->filters[type].meshes, index);

  SelectionTargetList *target_list = &selection->filters[type].targets;
  selection_target_list_remove_at_index(target_list, index);
}

void selection_manager_register_mesh_ref_list(SelectionManager *selection,
                                              MeshRefList *list,
                                              reg_id_t target,
                                              const SelectionType type) {
  for (size_t i = 0; i < list->count; i++)
    selection_manager_register_mesh(selection, list->entries[i], target, type);
}

/*
  Find the mesh filter and insert it into the drawn liset
 */
void selection_manager_enable_mesh(SelectionManager *selection, Mesh *mesh) {}
void selection_manager_disable_mesh(SelectionManager *selection, Mesh *mesh) {}

/**

   ▗▄▄▄▖▗▄▄▄ ▗▄▄▄▖▗▄▄▄▖▗▄▖ ▗▄▄▖
   ▐▌   ▐▌  █  █    █ ▐▌ ▐▌▐▌ ▐▌
   ▐▛▀▀▘▐▌  █  █    █ ▐▌ ▐▌▐▛▀▚▖
   ▐▙▄▄▖▐▙▄▄▀▗▄█▄▖  █ ▝▚▄▞▘▐▌ ▐▌

   Below: need the descriptor (scene, renderer, gizmo...). No-op on a data
   only manager.
 */

/**
   Main entry to add/remove a mesh from the selection, whatever the trigger
   (click, shortcut, UI):
   - find the mesh filter
   - add (shift keeps the current selection) or remove it
   - update the gizmo and the highlight
 */
void selection_manager_toggle_mesh(SelectionManager *selection, Mesh *mesh) {

  bool selected;
  SelectionFilter *filter =
      selection_manager_find_filter_of_mesh(selection, mesh, &selected, NULL);

  if (filter == NULL)
    return;

  if (!selected) {

    if (input_key(INPUT_KEY_SHIFT) == false)
      selection_manager_empty(selection);

    selection_filter_selection_add_mesh(filter, mesh, NULL);
  } else {
    selection_filter_selection_remove_mesh(filter, mesh);
  }

  selection_manager_sync_gizmo(selection);
  // every filter: without shift the other filters were emptied too
  selection_manager_refresh_highlight(selection);
}

void selection_manager_toggle_all(SelectionManager *selection) {

  if (selection_manager_count(selection))
    selection_manager_empty(selection);
  else
    selection_manager_all(selection);

  selection_manager_sync_gizmo(selection);
  selection_manager_refresh_highlight(selection);
}

void selection_manager_refresh_highlight(SelectionManager *selection) {

  if (selection->scene == NULL)
    return;

  for (SelectionType i = 0; i < SELECTION_TYPE_COUNT; i++)
    highlight_callbacks[i](selection, &selection->filters[i].selection);
}

void selection_manager_sync_gizmo(SelectionManager *selection) {

  Gizmo *gizmo = selection->gizmo;
  if (gizmo == NULL)
    return;

  Scene *scene = selection->scene;
  Renderer *renderer = selection->renderer;

  if (selection_manager_count(selection) > 0) {
    vec3 position;
    selection_manager_average_position(selection, &position);
    gizmo_set_position(gizmo, position);

    mesh_route_system_show_mesh_ref_list(scene, renderer,
                                         &gizmo->handles[gizmo->mode]);
  } else {
    mesh_route_system_hide_mesh_ref_list(scene, renderer,
                                         &gizmo->handles[gizmo->mode]);
  }
}

void selection_manager_set_gizmo_mode(SelectionManager *selection,
                                      GizmoMode mode) {

  Gizmo *gizmo = selection->gizmo;
  if (gizmo == NULL)
    return;

  Scene *scene = selection->scene;
  Renderer *renderer = selection->renderer;

  // hide the handles of the mode we leave
  mesh_route_system_hide_mesh_ref_list(scene, renderer,
                                       &gizmo->handles[gizmo->mode]);

  gizmo->mode = mode;
  // reset hover colored on change mode
  gizmo_reset_color_uniform(gizmo, selection->materials);

  // the gizmo raycast only targets the handles of the active mode
  selection->gizmo_raycast.entries[0] = &gizmo->interactive_handles[mode];

  selection_manager_sync_gizmo(selection);
}

/**

   ▗▖ ▗▖▗▄▄▄▖ ▗▄▄▖▗▖ ▗▖▗▖   ▗▄▄▄▖ ▗▄▄▖▗▖ ▗▖▗▄▄▄▖
   ▐▌ ▐▌  █  ▐▌   ▐▌ ▐▌▐▌     █  ▐▌   ▐▌ ▐▌  █
   ▐▛▀▜▌  █  ▐▌▝▜▌▐▛▀▜▌▐▌     █  ▐▌▝▜▌▐▛▀▜▌  █
   ▐▌ ▐▌▗▄█▄▖▝▚▄▞▘▐▌ ▐▌▐▙▄▄▖▗▄█▄▖▝▚▄▞▘▐▌ ▐▌  █

   Meshes: selected ones hold the RendererMeshFlag_Selection flag, which routes
   them to the outline passes:
   1. The stencil pass (included in the Default pass): the drawn mesh just
   writes in the stencil.
   2. The outline pass (always in front): reads the stencil result from the
   previous pass.
 */

static bool selection_contains(const SelectionObjectList *list,
                               const Mesh *mesh) {
  for (size_t i = 0; i < list->count; i++)
    if (list->entries[i].mesh == mesh)
      return true;
  return false;
}

// Line draw modes (wireframe/boundbox) show the selection as a tint on the
// wireframe shader. Same shader for both modes, so it is written once.
static void mesh_set_highlight_color(Mesh *mesh, const color *c) {
  // FIXME
  // Shader *shader = mesh_shader(mesh, MeshShaderType_Wireframe);
  // if (shader)
  //  shader_update_uniform_data(shader, 1, 0, (void *)c,
  //  ShaderUpdateFlag_None);
}

void selection_highlight_mesh(SelectionManager *selection,
                              SelectionObjectList *selected_objects) {

  static const color highlight_color = {1.0f, 0.0f, 0.0f, 1.0f};
  static const color default_color = {0.0f, 0.0f, 0.0f, 1.0f};

  Scene *scene = selection->scene;
  Renderer *renderer = selection->renderer;

  // meshes currently highlighted are the ones holding the Selection flag
  const MeshRefList *highlighted = NULL;
  if (scene_mesh_query_with_flags(scene, RendererMeshFlag_Selection,
                                  &highlighted) != SceneMeshCacheStatus_Success)
    return;

  MeshRefList changed;
  if (mesh_ref_list_create(&changed, SCENE_MESH_LIST_DEFAULT_CAPACITY) !=
      DynamicListStatus_Success)
    return;

  // 1. deselect. mesh_remove_flags is a pure write, so the cache list we are
  //    iterating stays untouched until the refresh below.
  for (size_t i = 0; i < highlighted->count; i++) {
    Mesh *mesh = highlighted->entries[i];

    if (selection_contains(selected_objects, mesh))
      continue;

    if (mesh_remove_flags(mesh, RendererMeshFlag_Selection)) {
      mesh_set_highlight_color(mesh, &default_color);
      mesh_ref_list_insert(&changed, mesh);
    }
  }

  // 2. select
  for (size_t i = 0; i < selected_objects->count; i++) {
    Mesh *mesh = selected_objects->entries[i].mesh;
    if (mesh == NULL)
      continue;

    if (mesh_add_flags(mesh, RendererMeshFlag_Selection)) {
      mesh_set_highlight_color(mesh, &highlight_color);
      mesh_ref_list_insert(&changed, mesh);
    }
  }

  // 3. refresh the cache once, route the changed meshes, update the counts
  mesh_route_system_update_mesh_ref_list(scene, renderer, &changed);

  mesh_ref_list_free(&changed);
}

/**
   Helpers: polymorphic objects, so each item hooks its own select / deselect
   callback (same idea as the transform callbacks).
 */
static void selection_helper_item_highlight(HelperItem *item,
                                            const Material *const *materials,
                                            bool select, MeshRefList *changed) {

  helper_transform_highlight_callback callback =
      select ? item->select_callback : item->deselect_callback;
  if (callback == NULL)
    return;

  const Material *before = mesh_material(item->mesh, MeshMaterial_Texture);
  callback(&(HelperHighlightCallback){.item = item, .materials = materials});

  if (mesh_material(item->mesh, MeshMaterial_Texture) != before)
    mesh_ref_list_insert(changed, item->mesh);
}

void selection_highlight_helper(SelectionManager *selection,
                                SelectionObjectList *list) {

  HelperManager *helpers = selection->helpers;
  if (helpers == NULL)
    return;

  // the callbacks only swap materials: collect the meshes that changed and
  // route them once at the end (same as the mesh highlight)
  MeshRefList changed;
  if (mesh_ref_list_create(&changed, SCENE_MESH_LIST_DEFAULT_CAPACITY) !=
      DynamicListStatus_Success)
    return;

  // disable selected ones
  for (size_t i = 0; i < helpers->list.count; i++) {
    Helper *helper = &helpers->list.entries[i];
    for (size_t j = 0; j < helper->items.count; j++)
      selection_helper_item_highlight(&helper->items.entries[j],
                                      helpers->materials, false, &changed);
  }

  // enable selected ones
  for (size_t i = 0; i < list->count; i++) {
    const RegEntry *reg_obj = reg_lookup(list->entries[i].target);
    if (reg_obj == NULL)
      continue;

    Helper *helper = (Helper *)reg_obj->ptr;
    for (size_t j = 0; j < helper->items.count; j++)
      selection_helper_item_highlight(&helper->items.entries[j],
                                      helpers->materials, true, &changed);
  }

  mesh_route_system_update_mesh_ref_list(selection->scene, selection->renderer,
                                         &changed);
  mesh_ref_list_free(&changed);
}
