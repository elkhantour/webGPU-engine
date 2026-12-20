#ifndef _MESH_UNIFORM_H_
#define _MESH_UNIFORM_H_

#include <stdbool.h>
#include <stdint.h>

#include "backend/ubo.h"
#include "mesh.h"
#include "ubo.h"

/*
  Probe / plane assignment. Written into the mesh's MeshUniform right away:
  no bucket refresh needed.
*/

static inline bool mesh_set_probe_reflection_plane(Mesh *mesh, UBO *pool,
                                                   ubo_type_t type,
                                                   uint32_t index) {
  if (mesh->probe_reflection_plane == index)
    return false;
  mesh->probe_reflection_plane = index;
  mesh_ubo_update(mesh, pool, type);
  return true;
}

static inline bool mesh_clear_probe_reflection_plane(Mesh *mesh, UBO *pool,
                                                     ubo_type_t type) {
  return mesh_set_probe_reflection_plane(mesh, pool, type, MESH_PROBE_NONE);
}

static inline bool mesh_set_probe_reflection_probe(Mesh *mesh, UBO *pool,
                                                   ubo_type_t type,
                                                   uint32_t index) {
  if (mesh->probe_reflection_probe == index)
    return false;
  mesh->probe_reflection_probe = index;
  mesh_ubo_update(mesh, pool, type);
  return true;
}

#endif
