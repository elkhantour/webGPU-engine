#ifndef _MESH_UNIFORM_H_
#define _MESH_UNIFORM_H_

#include <stdbool.h>
#include <stdint.h>

#include "core.h"
#include "ubo.h"

/*
  Probe / plane assignment. Written into the mesh's MeshUniform right away:
  no bucket refresh needed.
*/

static inline bool mesh_set_probe_reflection_plane(Mesh *mesh, uint32_t index) {
  if (mesh->probe_reflection_plane == index)
    return false;
  mesh->probe_reflection_plane = index;
  mesh_ubo_update(mesh);
  return true;
}

static inline bool mesh_clear_probe_reflection_plane(Mesh *mesh) {
  return mesh_set_probe_reflection_plane(mesh, MESH_PROBE_NONE);
}

static inline bool mesh_set_probe_reflection_probe(Mesh *mesh, uint32_t index) {
  if (mesh->probe_reflection_probe == index)
    return false;
  mesh->probe_reflection_probe = index;
  mesh_ubo_update(mesh);
  return true;
}

#endif
