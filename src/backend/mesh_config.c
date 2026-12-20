#include "mesh_config.h"
#include "backend/logger.h"
#include "backend/renderer/renderer.h"
#include "backend/shaders/shaders.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/ref_list.h"
#include "backend/pipeline/render.h"

#include <stdint.h>


const RendererMeshConfig *
renderer_mesh_config_from_preset(const RendererMeshPreset preset) {
  return &RENDERER_MESH_CONFIG_PRESET[preset];
}

const RendererMeshConfig *
renderer_mesh_config_from_pipeline(const RenderPipelineType pipeline_type) {

  if (pipeline_type == RENDER_PIPELINE_UNDEFINED) {
    logger_add(LoggerFlag_Error,
               "Couldn't find any valid type for mesh pipeline.");
    return NULL;
  }

  for (uint8_t i = 0; i < RendererMeshPreset_COUNT; i++)
    if (RENDERER_MESH_CONFIG_PRESET[i].pipeline == pipeline_type)
      return &RENDERER_MESH_CONFIG_PRESET[i];

  return NULL;
}

const RendererMeshConfig *
renderer_mesh_config_from_descriptor(const RendererMeshConfigDescriptor *desc) {

  for (uint8_t i = 0; i < RendererMeshPreset_COUNT; i++)
    if (RENDERER_MESH_CONFIG_PRESET[i].flags == desc->flags &&
        RENDERER_MESH_CONFIG_PRESET[i].layer == desc->layer &&
        RENDERER_MESH_CONFIG_PRESET[i].pipeline == desc->pipeline)
      return &RENDERER_MESH_CONFIG_PRESET[i];

  return NULL;
}
