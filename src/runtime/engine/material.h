#ifndef _ENGINE_MATERIAL_H_
#define _ENGINE_MATERIAL_H_

#include "engine.h"
#include "runtime/material/manager.h"
#include "runtime/mesh/mesh.h"

/*
  Flow:
    Mesh *mesh = rem_new_mesh();
    const Material *mat = engine_new_material(engine, Material_Pbr, &params);
    engine_material_set_texture(engine, mat, 0, diffuse_view);
    mesh_set_material(mesh, MeshMaterial_Texture, mat);  // before add
    engine_scene_add_mesh(engine, mesh, NULL, 0);

  Empty slots get the shared defaults at add (grey PBR, black wireframe).
  Meshes only point at materials: one material, many meshes, one batch.
*/

EXTERN_C_BEGIN

// params: PbrMaterialUniform, WireframeMaterialUniform... NULL = defaults
const Material *engine_new_material(Engine *, MaterialType, const void *params);
bool engine_material_set_params(Engine *, const Material *, const void *params);
// NULL view = fallback texture. Buckets pick the new bind group up by themselves.
bool engine_material_set_texture(Engine *, const Material *, uint32_t slot,
                                 WGPUTextureView);
// meshes using it must be given another material first
void engine_remove_material(Engine *, const Material *);

// for meshes already in a scene: also moves it to its new batch
void engine_mesh_set_material(Engine *, Mesh *, MeshMaterialSlot,
                              const Material *);

/* Pipeline a mesh is added with: its legacy shader's, else the pipeline its
   Texture material was built for, else PBR.
   TODO: proper material type -> pipeline mapping */
RenderPipelineType engine_mesh_pipeline(const Mesh *);

// fill the empty slots with the defaults (called by engine_scene_add_mesh*)
void engine_mesh_default_materials(Engine *, Mesh *);

EXTERN_C_END

#endif
