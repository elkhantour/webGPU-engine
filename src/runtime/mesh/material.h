#ifndef _MESH_MATERIAL_H_
#define _MESH_MATERIAL_H_

#include <stdbool.h>
#include <stdint.h>
#include <webgpu/webgpu.h>

#include "core.h"

EXTERN_C_BEGIN

/* Plain data: doesn't touch buckets. Use engine_mesh_set_material once the
   mesh is in a scene. */
void mesh_set_material(Mesh *, const MeshMaterialSlot, const struct Material *);

static inline const struct Material *mesh_material(const Mesh *mesh,
                                                   const MeshMaterialSlot slot) {
  return mesh->material[slot];
}

/* What buckets read. Both fall back to the legacy shader for the Texture slot.
   The bind group is returned by address: it stays a stable batch key when the
   material rebuilds its bind group (texture change). */
const WGPUBindGroup *mesh_material_bindgroup(const Mesh *, const MeshMaterialSlot);
uint32_t mesh_material_id(const Mesh *, const MeshMaterialSlot); // 0 = legacy

static inline bool mesh_has_material(const Mesh *mesh,
                                     const MeshMaterialSlot slot) {
  return mesh_material_bindgroup(mesh, slot) != NULL;
}

EXTERN_C_END

#endif
