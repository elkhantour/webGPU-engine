#include "material.h"

#include "backend/shaders/core.h"
#include "runtime/mesh/material.h"
#include "runtime/systems/mesh_route_system.h"

const Material *engine_new_material(Engine *engine, MaterialType type,
                                    const void *params) {
  return material_new(&engine->materials, type, params);
}

bool engine_material_set_params(Engine *engine, const Material *material,
                                const void *params) {
  return material_set_params(&engine->materials, material, params);
}

bool engine_material_set_texture(Engine *engine, const Material *material,
                                 uint32_t slot, WGPUTextureView view) {
  return material_set_texture(&engine->materials, material, slot, view);
}

void engine_remove_material(Engine *engine, const Material *material) {
  material_remove(&engine->materials, material);
}

void engine_mesh_set_material(Engine *engine, Mesh *mesh,
                              MeshMaterialSlot slot, const Material *material) {

  if (mesh_material(mesh, slot) == material)
    return;

  mesh_set_material(mesh, slot, material);
  mesh_route_system_refresh_mesh(engine_get_renderer(engine), mesh);
}

void engine_mesh_default_materials(Engine *engine, Mesh *mesh) {

  const MaterialManager *m = &engine->materials;

  // a legacy shader still fills the Texture slot
  if (!mesh_material(mesh, MeshMaterial_Texture) && !mesh->shader)
    mesh_set_material(mesh, MeshMaterial_Texture,
                      material_default(m, Material_Pbr));

  // fixed meshes have no wireframe topology (see renderer_build_mesh)
  if (!mesh_material(mesh, MeshMaterial_Wireframe) &&
      (mesh->render_config.flags & RendererMeshFlag_Fixed) == 0)
    mesh_set_material(mesh, MeshMaterial_Wireframe,
                      material_default(m, Material_Wireframe));
}

RenderPipelineType engine_mesh_pipeline(const Mesh *mesh) {

  if (mesh->shader)
    return std_render_pipeline_type(*mesh->shader->pipeline);

  const Material *material = mesh_material(mesh, MeshMaterial_Texture);
  return material ? material_pipeline(material) : RenderPipelineType_PBR;
}
