#ifndef _MATERIAL_MANAGER_H_
#define _MATERIAL_MANAGER_H_

#include <stdbool.h>
#include <stdint.h>
#include <webgpu/webgpu.h>

#include "backend/shaders/shaders.h"
#include "backend/ubo.h"
#include "material.h"
#include "utils/defines.h"

typedef struct {
  UBO params; // one list per type, 256-byte entries
  Material *records[Material_COUNT];
  const Material *defaults[Material_COUNT];
} MaterialManager;

EXTERN_C_BEGIN

// after the render pipelines exist (material layouts come from them)
void material_manager_init(MaterialManager *);
void material_manager_destroy(MaterialManager *);
void material_manager_draw_callback(void *); // data: MaterialManager *

// params: the type's plain uniform (PbrMaterialUniform...), NULL = defaults
const Material *material_new(MaterialManager *, MaterialType,
                             const void *params);
bool material_set_params(MaterialManager *, const Material *,
                         const void *params);
// NULL view = the type's fallback texture. Rebuilds the bind group: meshes
// using it must be refreshed in their buckets.
bool material_set_texture(MaterialManager *, const Material *, uint32_t slot,
                          WGPUTextureView);
void material_remove(MaterialManager *, const Material *);

// the pipeline the type's bind group layout comes from
RenderPipelineType material_pipeline(const Material *);

static inline const Material *material_default(const MaterialManager *m,
                                               MaterialType type) {
  return m->defaults[type];
}

EXTERN_C_END

#endif
