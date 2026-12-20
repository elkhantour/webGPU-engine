#ifndef _HELPER_LIST_H_
#define _HELPER_LIST_H_

#include <stddef.h>

#include "backend/registry.h"
#include "runtime/helper/helper.h"
#include "utils/dyli.h"
#include "utils/name.h"

/*
  HELPERS
  Helper meshes are separated from the objects they represent (cameras,
  lights, probes). Each Helper gathers its items (one mesh each) and points
  at its target object. The HelperManager keeps every Helper in a HelperList.

      Mesh Pool
     .----------.
     |  Mesh 1  | -----------.
     |----------|            |       Helper
     |  Mesh 2  | -----------|   .-------------.
     |----------|            '-> |  items [*]  |
     |  Mesh n  |                |  count 2    |
     '----------'                |  -          |
                             .-> |  target *   |
      Object Pool           |    '-------------'
     .-----------.          |
     | Camera 1  | ---------'
     |-----------|
     | Camera n  |
     '-----------'

 */

/* === HELPER (list of items) === */

static inline const char *helper_get_name(Helper *helper) {
  return helper->name;
}

static inline void helper_set_name(Helper *helper, const char *name) {
  name_copy(name, helper->name);
}

static inline DynamicListStatus helper_create(Helper *helper, size_t capacity,
                                              const char *name,
                                              const RegEntryType type) {

  helper->id = reg_register(helper, type);
  helper_set_name(helper, name == 0 ? "Helper" : name);

  DynamicListStatus status =
      DYLI_CREATE(&helper->items, capacity, sizeof(HelperItem), "Helper Items");

  // first item is the origin (pointer stays valid: capacity is preallocated)
  helper->origin = &helper->items.entries[HELPER_ORIGIN_INDEX];
  return status;
}

static inline HelperItem *helper_insert_item(Helper *helper, HelperItem *item) {

  if (DYLI_INSERT(&helper->items, (void *)item, 1) != DynamicListStatus_Success)
    return NULL;

  return item;
}

static inline HelperItem *helper_new_item(Helper *helper) {

  HelperItem *item = (HelperItem *)DYLI_NEW_ENTRY(&helper->items);

  if (item)
    item->id = reg_register(item, RegEntryType_HelperItem);

  return item;
}

static inline DynamicListStatus helper_remove_item(Helper *helper,
                                                   HelperItem *item) {
  return DYLI_REMOVE(&helper->items, (void *)item);
}

static inline DynamicListStatus helper_destroy(Helper *helper) {
  return DYLI_FREE(&helper->items);
}

static inline HelperItem *helper_origin(Helper *helper) {
  return &helper->items.entries[HELPER_ORIGIN_INDEX];
}

/* === HELPER LIST (every helper, owned by HelperManager) === */

static inline DynamicListStatus helper_list_create(HelperList *list,
                                                   size_t capacity) {
  return DYLI_CREATE(list, capacity, sizeof(Helper), "Helper List");
}

static inline Helper *helper_list_new_entry(HelperList *list) {
  return (Helper *)DYLI_NEW_ENTRY(list);
}

static inline DynamicListStatus helper_list_remove(HelperList *list,
                                                   Helper *entry) {
  return DYLI_REMOVE(list, (void *)entry);
}

static inline DynamicListStatus helper_list_destroy(HelperList *list) {
  return DYLI_FREE(list);
}

#endif
