#include "ubo.h"

#include <cglm/mat4.h>
#include <string.h>

#include "backend/logger.h"
#include "backend/ubo.h"
#include "core.h"
#include "runtime/engine/ubo.h"
#include "utils/system.h"

void mesh_ubo_bind(Mesh *mesh, UBO *pool, ubo_type_t type) {

  if (mesh->ubo.uniform)
    return;

  UBOSlot slot = ubo_new_entry(pool, type);
  if (!slot.uniform) {
    logger_add(LoggerFlag_Error, "Mesh '%s': mesh pool is full.", mesh->name);
    return;
  }

  mesh->ubo = (MeshUBOSlot){
      .uniform = (MeshUniform *)slot.uniform,
      .id = slot.id,
      .pool = pool,
      .type = type,
  };

  mesh_ubo_update(mesh);
}

void mesh_ubo_unbind(Mesh *mesh) {

  if (!mesh->ubo.uniform)
    return;

  ubo_remove_entry(mesh->ubo.pool, mesh->ubo.type, mesh->ubo.id);
  mesh->ubo = (MeshUBOSlot){0};
}

void mesh_ubo_update(Mesh *mesh) {

  MeshUniform *u = mesh->ubo.uniform;
  if (!u)
    return;

  glm_mat4_copy(mesh->model, u->world);

  for (int i = 0; i < 3; i++) {
    u->aabb_min[i] = mesh->topology.boundbox.world.min[i];
    u->aabb_max[i] = mesh->topology.boundbox.world.max[i];
  }
  u->aabb_min[3] = u->aabb_max[3] = 0.0f;

  u->probe_index = mesh->probe_reflection_probe;
  u->plane_index = mesh->probe_reflection_plane;

  ubo_update_queue_insert(mesh->ubo.pool, mesh->ubo.type, mesh->ubo.id);
}
