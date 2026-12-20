#include "manager.h"

#include <stdlib.h>
#include <string.h>

#include "backend/context.h"
#include "backend/logger.h"
#include "backend/shaders/shaders.h"
#include "backend/shaders/include/bind_layouts.h"
#include "backend/std_resources/samplers.h"
#include "backend/std_resources/textures.h"
#include "runtime/geometry/line/line.h" // LINE_THICKNESS_BASE
#include "runtime/material/material.h"

#define MATERIAL_BINDING_NONE UINT32_MAX

UBO_DEFINE_DESCRIPTORS(Material, MATERIAL_LIST);

/*
  What differs between material types. The bind group layout is taken from
  `layout` (group MATERIAL_GROUP): pipelines sharing that group layout (PBR,
  PBR_DoubleSided, PBR_Alpha, Reflection) accept the same bind group.
*/
typedef struct {
  RenderPipelineType layout;
  size_t params_size;
  const void *params_default;
  uint32_t params_binding;
  uint32_t texture_count; // textures use bindings 0..count-1
  TextureViewType texture_default[MATERIAL_MAX_TEXTURES];
  uint32_t sampler_binding;
} MaterialTypeInfo;

static const PbrMaterialUniform pbr_default = {
    .base_color_factor = {0.8f, 0.8f, 0.8f, 1.0f},
    .metallic_factor = 0.0f,
    .roughness_factor = 0.5f,
    .specular_factor = 0.5f,
    .normal_scale = 1.0f,
    .occlusion_strength = 1.0f,
};

static const WireframeMaterialUniform wireframe_default = {
    .color = {0.0f, 0.0f, 0.0f, 1.0f},
    .thickness = LINE_THICKNESS_BASE,
};

static const GlassMaterialUniform glass_default = {
    .roughness = 0.05f,
    .frost_scale = 1.0f,
    .color = {1.0f, 1.0f, 1.0f, 1.0f},
};

static const GridMaterialUniform grid_default = {
    .color = {0.5f, 0.5f, 0.5f, 1.0f},
    .size = 100.0f,
    .cell_size = 1.0f,
    .thickness = 0.02f,
};

static const BillboardMaterialUniform billboard_default = {
    .size_mode = BillboardSizeMode_Screen,
    .pixel_size = 10.0f,
};

static const UnlitMaterialUniform unlit_default = {
    .color = {1.0f, 1.0f, 1.0f, 1.0f},
    .fixed_scale = 1.0f,
};

static const SkyboxMaterialUniform skybox_default = {
    .blur = 0.0f,
};

static const MaterialTypeInfo MATERIAL_INFO[Material_COUNT] = {
    [Material_Pbr] =
        {
            .layout = RenderPipelineType_PBR,
            .params_size = sizeof(PbrMaterialUniform),
            .params_default = &pbr_default,
            .params_binding = 6,
            .texture_count =
                5, // diffuse, metallic, normal, emissive, occlusion
            .texture_default =
                {
                    TextureViewType_Float,
                    TextureViewType_Float,
                    TextureViewType_FloatNormal,
                    TextureViewType_FloatBlack,
                    TextureViewType_Float,
                },
            .sampler_binding = 5,
        },
    [Material_Wireframe] =
        {
            .layout = RenderPipelineType_Line,
            .params_size = sizeof(WireframeMaterialUniform),
            .params_default = &wireframe_default,
            .params_binding = 0,
            .sampler_binding = MATERIAL_BINDING_NONE,
        },
    [Material_Glass] =
        {
            .layout = RenderPipelineType_GlassProbePlane,
            .params_size = sizeof(GlassMaterialUniform),
            .params_default = &glass_default,
            .params_binding = 0,
            .sampler_binding = MATERIAL_BINDING_NONE,
        },
    [Material_Grid] =
        {
            .layout = RenderPipelineType_Grid,
            .params_size = sizeof(GridMaterialUniform),
            .params_default = &grid_default,
            .params_binding = 0,
            .sampler_binding = MATERIAL_BINDING_NONE,
        },
    [Material_Billboard] =
        {
            .layout = RenderPipelineType_Billboard,
            .params_size = sizeof(BillboardMaterialUniform),
            .params_default = &billboard_default,
            .params_binding = 2,
            .texture_count = 1,
            .texture_default = {TextureViewType_Float},
            .sampler_binding = 1,
        },
    [Material_Unlit] =
        {
            .layout = RenderPipelineType_Unlit,
            .params_size = sizeof(UnlitMaterialUniform),
            .params_default = &unlit_default,
            .params_binding = 0,
            .sampler_binding = MATERIAL_BINDING_NONE,
        },
    [Material_Unlit_Stencil] =
        {
            .layout = RenderPipelineType_Unlit_Stencil,
            .params_size = sizeof(UnlitMaterialUniform),
            .params_default = &unlit_default,
            .params_binding = 0,
            .sampler_binding = MATERIAL_BINDING_NONE,
        },
    [Material_Skybox] =
        {
            .layout = RenderPipelineType_Skybox,
            .params_size = sizeof(SkyboxMaterialUniform),
            .params_default = &skybox_default,
            .params_binding = 2,
            .sampler_binding = 1,
            .texture_count = 1,
            .texture_default = {TextureViewType_FloatCube},
        },
};

RenderPipelineType material_pipeline(const Material *material) {
  return MATERIAL_INFO[material->type].layout;
}

static Material *record(MaterialManager *m, const Material *material) {
  if (!material || !material->alive)
    return NULL;
  return &m->records[material->type][material->id];
}

static void build_bindgroup(MaterialManager *m, Material *material) {

  const MaterialTypeInfo *info = &MATERIAL_INFO[material->type];

  if (material->bindgroup) {
    wgpuBindGroupRelease(material->bindgroup);
    material->bindgroup = NULL;
  }

  WGPUBindGroupEntry entries[MATERIAL_MAX_TEXTURES + 2];
  uint32_t count = 0;

  for (uint32_t i = 0; i < info->texture_count; i++)
    entries[count++] = (WGPUBindGroupEntry){
        .binding = i,
        .textureView = material->textures[i],
    };

  if (info->sampler_binding != MATERIAL_BINDING_NONE)
    entries[count++] = (WGPUBindGroupEntry){
        .binding = info->sampler_binding,
        .sampler = std_sampler(SamplerType_Linear),
    };

  // this material's slice of the pool
  entries[count++] = (WGPUBindGroupEntry){
      .binding = info->params_binding,
      .buffer = ubo_buffer_handle(&m->params, material->type),
      .offset = ubo_offset(&m->params, material->type, material->id),
      .size = info->params_size,
  };

  WGPUBindGroupLayout layout = wgpuRenderPipelineGetBindGroupLayout(
      (*std_render_pipeline(info->layout))->handle, MATERIAL_GROUP);

  material->bindgroup = wgpuDeviceCreateBindGroup(
      context_device(), &(WGPUBindGroupDescriptor){
                            .label = Material_DESCRIPTORS[material->type].label,
                            .layout = layout,
                            .entryCount = count,
                            .entries = entries,
                        });

  wgpuBindGroupLayoutRelease(layout);
}

void material_manager_init(MaterialManager *m) {

  *m = (MaterialManager){0};

  ubo_init(&m->params, &(UBODescriptor){
                           .label = "Material",
                           .entries = Material_DESCRIPTORS,
                           .count = Material_COUNT,
                       });

  for (uint32_t t = 0; t < Material_COUNT; t++)
    m->records[t] = calloc(Material_DESCRIPTORS[t].capacity, sizeof(Material));

  // shared defaults, never removed
  for (uint32_t t = 0; t < Material_COUNT; t++)
    m->defaults[t] = material_new(m, (MaterialType)t, NULL);
}

void material_manager_destroy(MaterialManager *m) {

  for (uint32_t t = 0; t < Material_COUNT; t++) {
    for (size_t i = 0; i < Material_DESCRIPTORS[t].capacity; i++)
      if (m->records[t][i].bindgroup)
        wgpuBindGroupRelease(m->records[t][i].bindgroup);
    free(m->records[t]);
  }

  ubo_destroy(&m->params);
  *m = (MaterialManager){0};
}

void material_manager_draw_callback(void *data) {
  ubo_draw_callback(&((MaterialManager *)data)->params);
}

const Material *material_new(MaterialManager *m, MaterialType type,
                             const void *params) {

  const MaterialTypeInfo *info = &MATERIAL_INFO[type];

  UBOSlot slot = {.uniform = (void *)(params ? params : info->params_default)};
  if (ubo_insert_entry(&m->params, type, &slot) != UBOStatus_Success) {
    logger_add(LoggerFlag_Warning, "Material '%s': list is full.",
               Material_DESCRIPTORS[type].label);
    return NULL;
  }

  Material *material = &m->records[type][slot.id];
  *material = (Material){.type = type, .id = slot.id, .alive = true};

  for (uint32_t i = 0; i < info->texture_count; i++)
    material->textures[i] = std_texture_view(info->texture_default[i]);

  build_bindgroup(m, material);
  return material;
}

bool material_set_params(MaterialManager *m, const Material *material,
                         const void *params) {

  Material *mat = record(m, material);
  if (!mat || !params)
    return false;

  void *dst = ubo_entry(&m->params, mat->type, mat->id);
  memcpy(dst, params, MATERIAL_INFO[mat->type].params_size);
  ubo_update_queue_insert(&m->params, mat->type, mat->id);
  return true;
}

bool material_set_texture(MaterialManager *m, const Material *material,
                          uint32_t slot, WGPUTextureView view) {

  Material *mat = record(m, material);
  if (!mat)
    return false;

  const MaterialTypeInfo *info = &MATERIAL_INFO[mat->type];
  if (slot >= info->texture_count)
    return false;

  mat->textures[slot] =
      view ? view : std_texture_view(info->texture_default[slot]);
  build_bindgroup(m, mat);
  return true;
}

void material_remove(MaterialManager *m, const Material *material) {

  Material *mat = record(m, material);
  if (!mat || mat == m->defaults[mat->type])
    return;

  if (mat->bindgroup)
    wgpuBindGroupRelease(mat->bindgroup);

  ubo_remove_entry(&m->params, mat->type, mat->id);
  *mat = (Material){0};
}
