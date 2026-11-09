#ifndef _SCENE_EDITOR_SELECTION_TARGET_LIST_H_
#define _SCENE_EDITOR_SELECTION_TARGET_LIST_H_

#include <stddef.h>

#include "backend/registry.h"
#include "runtime/scene/core.h"
#include "utils/dyli.h"

#include "backend/registry.h"
#include "runtime/scene/core.h"
#include "utils/dyli.h"

static inline DynamicListStatus
scene_selection_target_list_create(SceneSelectionTargetList *list,
                                   size_t capacity) {

  return DYLI_CREATE(list, capacity, sizeof(reg_id_t),
                     "Scene selection target list");
}

static inline reg_id_t *
scene_selection_target_list_insert(SceneSelectionTargetList *list,
                                   reg_id_t entry) {

  if (DYLI_INSERT(list, (void *)&entry, 1) != DynamicListStatus_Success)
    return NULL;

  return &list->entries[list->count - 1];
}

static inline reg_id_t *
scene_selection_target_list_new_entry(SceneSelectionTargetList *list) {
  return (reg_id_t *)DYLI_NEW_ENTRY(list);
}

static inline DynamicListStatus
scene_selection_target_list_empty(SceneSelectionTargetList *list) {
  return DYLI_EMPTY(list);
}

static inline DynamicListStatus
scene_selection_target_list_free(SceneSelectionTargetList *list) {
  return DYLI_FREE(list);
}

static inline DynamicListStatus
scene_selection_target_list_append(const SceneSelectionTargetList *src,
                                   SceneSelectionTargetList *dest) {
  return DYLI_APPEND(dest, src->entries, src->count);
}

static inline DynamicListStatus
scene_selection_target_remove_at_index(SceneSelectionTargetList *list,
                                       size_t index) {
  return DYLI_REMOVE_AT(list, index);
}

#endif
