#ifndef _MESH_UBO_H_
#define _MESH_UBO_H_

#include <cglm/types.h>
#include <stdint.h>

#include "backend/ubo.h"
#include "utils/defines.h"

/*
  One entry per mesh in the engine mesh pool (EngineUBO.mesh, Storage).
  Every bucket drawing the mesh points at it (InstanceRef.mesh), so moving a
  mesh writes this entry only. Mirrors `MeshData` in core/types.slang.
*/
typedef struct {
  mat4 world;
  vec4 aabb_min; // world bounds, w unused
  vec4 aabb_max;
  uint32_t probe_index; // MESH_PROBE_NONE = none
  uint32_t plane_index; // MESH_PROBE_NONE = none
  uint32_t _pad[2];
} MeshUniform;

_Static_assert(sizeof(MeshUniform) == 112, "MeshUniform must be 112 bytes");

/* Handle to the mesh's entry. uniform == NULL: not in a scene. */
typedef struct {
  MeshUniform *uniform;
  ubo_id_t id;
  // TODO Do we really want to keep the UBO Pool in the UBOSlot itself? Seems
  // crossdomain, but convenient to update the UBO (mat4, AABB) upon mesh
  UBO *pool;
  ubo_type_t type;
} MeshUBOSlot;

typedef struct Mesh Mesh;

EXTERN_C_BEGIN

// take / give back an entry (engine add / remove)
void mesh_ubo_bind(Mesh *, UBO *pool, ubo_type_t type);
void mesh_ubo_unbind(Mesh *);

// write transform, bounds, probe / plane and queue the upload. Called by the
// transform setters and the probe setters: no need to call it yourself.
void mesh_ubo_update(Mesh *);

EXTERN_C_END

#endif
