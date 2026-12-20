#ifndef _MATERIAL_H_
#define _MATERIAL_H_

#include <stdbool.h>
#include <webgpu/webgpu.h>

#include "backend/ubo.h"
#include "uniform.h"

enum {
  MATERIAL_MAX_TEXTURES = 5,
};

// clang-format off
#define MATERIAL_LIST(_, P)                                                 \
    _(P, Pbr,             PbrMaterialUniform,        256,     Uniform)      \
    _(P, Wireframe,       WireframeMaterialUniform,   64,     Uniform)      \
    _(P, Glass,           GlassMaterialUniform,       64,     Uniform)      \
    _(P, Grid,            GridMaterialUniform,         4,     Uniform)      \
    _(P, Billboard,       BillboardMaterialUniform,   16,     Uniform)      \
    _(P, Unlit,           UnlitMaterialUniform,       64,     Uniform)      \
    _(P, Unlit_Stencil,   UnlitMaterialUniform,       16,     Uniform)      \
    _(P, Skybox,          SkyboxMaterialUniform,       4,     Uniform)
// clang-format on

// enum MaterialType { Material_Pbr, ..., Material_COUNT }
UBO_DECLARE_TYPES(Material, MATERIAL_LIST);

/* One material instance. Records live in fixed arrays: pointers stay valid
   until the material is removed. Meshes keep a `const Material *`. */
typedef struct Material {
  MaterialType type;
  ubo_id_t id; // pool slot = InstanceInfo.material_id
  WGPUTextureView textures[MATERIAL_MAX_TEXTURES];
  WGPUBindGroup bindgroup;
  bool alive; // TODO Why ??
} Material;

#endif
