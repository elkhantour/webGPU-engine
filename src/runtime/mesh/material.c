#include "material.h"

#include "backend/shaders/include/bind_layouts.h"
#include "runtime/material/material.h"

void mesh_set_material(Mesh *mesh, const MeshMaterialSlot slot,
                       const Material *material) {
  mesh->material[slot] = material;
}

const WGPUBindGroup *mesh_material_bindgroup(const Mesh *mesh,
                                             const MeshMaterialSlot slot) {

  const Material *material = mesh->material[slot];
  if (material)
    return &material->bindgroup;

  if (slot == MeshMaterial_Texture && mesh->shader)
    return &mesh->shader->bind_groups.entries[MATERIAL_GROUP].bind_group;

  return NULL;
}

uint32_t mesh_material_id(const Mesh *mesh, const MeshMaterialSlot slot) {
  const Material *material = mesh->material[slot];
  return material ? (uint32_t)material->id : 0;
}
