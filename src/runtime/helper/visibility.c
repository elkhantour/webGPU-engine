#include "visibility.h"

#include "runtime/systems/mesh_route_system.h"

static bool helper_type_matches(reg_id_t id, const RegEntryType *types,
                                size_t count) {
  const RegEntry *entry = reg_lookup(id);
  if (entry == NULL)
    return false;

  for (size_t i = 0; i < count; i++)
    if (entry->type == types[i])
      return true;

  return false;
}

void helper_manager_set_visibility(HelperManager *helpers, Scene *scene,
                                   Renderer *renderer,
                                   const RegEntryType *types, size_t count,
                                   bool visible) {

  for (size_t i = 0; i < helpers->list.count; i++) {

    Helper *helper = &helpers->list.entries[i];
    if (!helper_type_matches(helper->id, types, count))
      continue;

    for (size_t k = 0; k < helper->items.count; k++) {
      Mesh *mesh = helper->items.entries[k].mesh;
      if (visible)
        mesh_route_system_show_mesh(scene, renderer, mesh);
      else
        mesh_route_system_hide_mesh(scene, renderer, mesh);
    }
  }
}
