#include "texture_list.h"

#include "ao_bake.h"
#include "runtime/mesh/mesh.h"
#include "runtime/texture/texture.h"
#include "utils/dyli.h"

DynamicListStatus ao_bake_texture_list_create(AOBakeTextureList *list,
                                              size_t capacity) {
  return DYLI_CREATE(list, capacity, sizeof(AOBakeTextureListEntry),
                     "AO Texture List");
}

DynamicListStatus ao_bake_texture_list_insert(AOBakeTextureList *list,
                                              AOBakeTextureListEntry *entry) {
  return DYLI_INSERT(list, (void *)entry, 1);
}

AOBakeTextureListEntry *
ao_bake_texture_list_new_entry(AOBakeTextureList *list) {
  return (AOBakeTextureListEntry *)DYLI_NEW_ENTRY(list);
}

DynamicListStatus ao_bake_texture_list_remove(AOBakeTextureList *list,
                                              AOBakeTextureListEntry *entry) {
  return DYLI_REMOVE(list, (void *)entry);
}

DynamicListStatus ao_bake_texture_list_destroy(AOBakeTextureList *list,
                                               AOBakeTextureListEntry *entry) {
  return DYLI_FREE(list);
}

Texture *ao_bake_texture_list_find(AOBakeTextureList *list, Mesh *mesh,
                                   size_t *index) {
  for (size_t i = 0; i < list->count; i++)
    if (list->entries[i].owner == mesh) {
      if (index)
        *index = i;
      return &list->entries[i].texture;
    }

  if (index)
    *index = DYLI_INVALID_INDEX;

  return NULL;
}
