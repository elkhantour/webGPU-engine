#ifndef _GUI_TREE_H_
#define _GUI_TREE_H_

#include "backend/registry.h"
#include "utils/dyli.h"

enum {
  GUI_TREE_CAPACITY = 128,
};

typedef DYNAMIC_LIST(reg_id_t) GUITree;

EXTERN_C_BEGIN

static inline DynamicListStatus gui_tree_create(GUITree *tree,
                                                size_t capacity) {
  return DYLI_CREATE(tree, capacity, sizeof(reg_id_t), "Scene editor UI tree");
}

static inline reg_id_t *gui_tree_insert(GUITree *tree, reg_id_t entry) {
  if (DYLI_INSERT(tree, &entry, 1) != DynamicListStatus_Success)
    return NULL;

  return tree->entries + (tree->count - 1);
}

static inline reg_id_t *gui_tree_new_entry(GUITree *tree) {
  return DYLI_NEW_ENTRY(tree);
}

static inline DynamicListStatus gui_tree_empty(GUITree *tree) {
  return DYLI_EMPTY(tree);
}

static inline DynamicListStatus gui_tree_free(GUITree *tree) {
  return DYLI_FREE(tree);
}

static inline DynamicListStatus gui_tree_append(const GUITree *src,
                                                GUITree *dest) {
  return DYLI_APPEND(dest, src->entries, src->count);
}

static inline DynamicListStatus gui_tree_remove_at_index(GUITree *tree,
                                                         size_t index) {
  return DYLI_REMOVE_AT(tree, index);
}

EXTERN_C_END

#endif
