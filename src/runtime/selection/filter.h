#ifndef _SELECTION_FILTER_H_
#define _SELECTION_FILTER_H_

#include <stdbool.h>
#include <stddef.h>

#include "backend/logger.h"
#include "backend/registry.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/ref_list.h"
#include "utils/dyli.h"

typedef enum {
  SelectionFilterStatus_Success,
  SelectionFilterStatus_MeshAlreadySelected,
  SelectionFilterStatus_MeshUnfound,
  SelectionFilterStatus_UndefError,
} SelectionFilterStatus;

typedef struct {
  Mesh *mesh;
  reg_id_t target;
  vec3 initial_attribute;
} SelectionObject;

typedef DYNAMIC_LIST(SelectionObject) SelectionObjectList;
typedef DYNAMIC_LIST(reg_id_t) SelectionTargetList;

// linked attribtutes ( mesh[i] + targets[i] => Selection Object )
typedef struct {
  MeshRefList meshes;

  SelectionTargetList targets;
  SelectionObjectList selection;

  void *highlight_data;
  void *transform_data;

} SelectionFilter;

EXTERN_C_BEGIN

/* Filters */

void selection_filter_set_all_active(SelectionFilter *);
void selection_filter_set_all_inactive(SelectionFilter *);

static inline SelectionFilterStatus
selection_filter_selection_remove_mesh(SelectionFilter *, Mesh *);

static inline SelectionFilterStatus
selection_filter_selection_add_mesh(SelectionFilter *, Mesh *, const size_t *);

static inline SelectionObject *
selection_filter_selection_find_mesh(SelectionFilter *, Mesh *, size_t *);

static inline DynamicListStatus
selection_filter_selection_empty(SelectionFilter *);

DynamicListStatus selection_filter_selection_empty(SelectionFilter *filter) {
  return DYLI_EMPTY(&filter->selection);
}

SelectionObject *selection_filter_selection_find_mesh(SelectionFilter *filter,
                                                      Mesh *mesh,
                                                      size_t *index) {

  for (size_t i = 0; i < filter->selection.count; i++)
    if (filter->selection.entries[i].mesh == mesh) {
      if (index)
        *index = i;
      return &filter->selection.entries[i];
    }

  if (index)
    *index = DYLI_INVALID_INDEX;

  return NULL;
}

/**
   Create a SelectionObject from the mesh and linked target and insert it
   to the filter selection list.

    .----------.                .---------------.
    |   Mesh   |------.         | Selection Obj |
    '----------'      |________ | + Mesh        |
    .----------.      |         | + Target      |
    |  Target  |------'         | + Init Attr   |
    '----------'                '---------------'

 */
SelectionFilterStatus
selection_filter_selection_add_mesh(SelectionFilter *filter, Mesh *mesh,
                                    const size_t *attr_index) {

  size_t index = MESH_REF_LIST_UNFOUND_ENTRY;

  if (attr_index == NULL) {
    mesh_ref_list_find(&filter->meshes, mesh, &index);
  } else {
    index = *attr_index;
  }

  if (index == MESH_REF_LIST_UNFOUND_ENTRY) {
    logger_add(LoggerFlag_Warning,
               "Selection mesh not found within the selection filter.");
    return SelectionFilterStatus_MeshUnfound;
  } else if (index >= filter->targets.count) {
    logger_add(LoggerFlag_Warning,
               "Selection mesh index is superior to target count.");
    return SelectionFilterStatus_MeshUnfound;
  }

  SelectionObjectList *selection = &filter->selection;

  SelectionObject object = {
      .initial_attribute = 0,
      .mesh = mesh,
      .target = filter->targets.entries[index],
  };

  DynamicListStatus insert = DYLI_INSERT(selection, (void *)&object, 1);

  for (size_t i = 0; i < mesh->children.count; i++)
    selection_filter_selection_add_mesh(filter, mesh->children.entries[i],
                                        NULL);

  return insert == DynamicListStatus_Success ? SelectionFilterStatus_Success
                                             : SelectionFilterStatus_UndefError;
}

SelectionFilterStatus
selection_filter_selection_remove_mesh(SelectionFilter *filter, Mesh *mesh) {

  // find mesh index
  size_t index = MESH_REF_LIST_UNFOUND_ENTRY;
  SelectionObject *selected_object =
      selection_filter_selection_find_mesh(filter, mesh, &index);

  if (index == DYLI_INVALID_INDEX)
    return SelectionFilterStatus_MeshUnfound;

  SelectionObjectList *selection_list = &filter->selection;

  DynamicListStatus remove = DYLI_REMOVE_AT(selection_list, index);

  for (size_t i = 0; i < mesh->children.count; i++)
    selection_filter_selection_remove_mesh(filter, mesh->children.entries[i]);

  return remove == DynamicListStatus_Success ? SelectionFilterStatus_Success
                                             : SelectionFilterStatus_UndefError;
}

EXTERN_C_END

#endif
