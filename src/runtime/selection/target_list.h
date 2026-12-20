#ifndef _SELECTION_TARGET_LIST_H_
#define _SELECTION_TARGET_LIST_H_

#include <stddef.h>

#include "backend/registry.h"
#include "runtime/selection/filter.h"
#include "utils/dyli.h"

static inline DynamicListStatus
selection_target_list_create(SelectionTargetList *list, size_t capacity) {

  return DYLI_CREATE(list, capacity, sizeof(reg_id_t),
                     "Scene selection target list");
}

static inline reg_id_t *selection_target_list_insert(SelectionTargetList *list,
                                                     reg_id_t entry) {

  if (DYLI_INSERT(list, (void *)&entry, 1) != DynamicListStatus_Success)
    return NULL;

  return &list->entries[list->count - 1];
}

static inline reg_id_t *
selection_target_list_new_entry(SelectionTargetList *list) {
  return (reg_id_t *)DYLI_NEW_ENTRY(list);
}

static inline DynamicListStatus
selection_target_list_empty(SelectionTargetList *list) {
  return DYLI_EMPTY(list);
}

static inline DynamicListStatus
selection_target_list_free(SelectionTargetList *list) {
  return DYLI_FREE(list);
}

static inline DynamicListStatus
selection_target_list_append(const SelectionTargetList *src,
                             SelectionTargetList *dest) {
  return DYLI_APPEND(dest, src->entries, src->count);
}

static inline DynamicListStatus
selection_target_list_remove_at_index(SelectionTargetList *list, size_t index) {
  return DYLI_REMOVE_AT(list, index);
}

#endif
