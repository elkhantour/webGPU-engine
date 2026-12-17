#include "core.h"

#include <stddef.h>

#include "backend/logger.h"
#include "backend/resource_manager.h"
#include "backend/shaders/core.h"
#include "backend/ubo.h"
#include "runtime/engine/ubo.h"
#include "runtime/mesh/core.h"
#include "runtime/pipeline/render.h"
#include "runtime/shader/core.h"
#include "runtime/shader/update.h"
#include "utils/color.h"

/**
   ▗▖  ▗▖ ▗▄▖▗▄▄▄▖▗▄▄▄▖▗▖  ▗▖▗▄▄▄▖
   ▐▛▚▖▐▌▐▌ ▐▌ █    █  ▐▌  ▐▌▐▌
   ▐▌ ▝▜▌▐▛▀▜▌ █    █  ▐▌  ▐▌▐▛▀▀▘
   ▐▌  ▐▌▐▌ ▐▌ █  ▗▄█▄▖ ▝▚▞▘ ▐▙▄▄▖

    ▗▄▄▖▗▖ ▗▖ ▗▄▖ ▗▄▄▄ ▗▄▄▄▖▗▄▄▖  ▗▄▄▖
   ▐▌   ▐▌ ▐▌▐▌ ▐▌▐▌  █▐▌   ▐▌ ▐▌▐▌
    ▝▀▚▖▐▛▀▜▌▐▛▀▜▌▐▌  █▐▛▀▀▘▐▛▀▚▖ ▝▀▚▖
   ▗▄▄▞▘▐▌ ▐▌▐▌ ▐▌▐▙▄▄▀▐▙▄▄▖▐▌ ▐▌▗▄▄▞▘

 */

static bool is_texture(const MeshShaderType type) {
  return type == MeshShaderType_Texture || type == MeshShaderType_Reflection;
}

Shader *mesh_shader(Mesh *mesh, const MeshShaderType type) {
  return is_texture(type) ? mesh->shader : NULL;
}

void mesh_set_shader(Mesh *mesh, const MeshShaderType type, Shader *src) {
  if (is_texture(type))
    mesh->shader = src;
}

MeshStatus mesh_shader_create(Mesh *mesh, const ShaderCreateDescriptor *desc) {

  // FIXME
  return MeshStatus_Success;

  if (mesh->shader)
    return MeshStatus_AlreadyCreated;

  Shader *shader = rem_new_shader();
  if (!shader) {
    logger_add(LoggerFlag_Error,
               "Unable to create shader for mesh '%s'. Max capacity reached.",
               mesh->name);
    return MeshStatus_AllocFail;
  }

  shader_create(shader, desc);
  mesh->shader = shader;
  return MeshStatus_Success;
}

/**
   Bind the view pool to a mesh shader's scene group: one View (camera, light
   or probe face), the entry being picked per pass by dynamic offset.
 */
void mesh_shader_bind_mvp(Mesh *mesh, const MeshShaderType shader_type,
                          UBO *view) {

  Shader *shader = mesh_shader(mesh, shader_type);
  if (!shader)
    return;

  const PipelineBindingMVP *mvp = shader_pipeline(shader)->bindings.mvp;
  if (!mvp || mvp->view == PIPELINE_BINDING_UNDEFINED)
    return;

  shader_update_uniform_buffer(shader, mvp->group, mvp->view,
                               ubo_buffer_handle(view, ViewUBO_View), 0,
                               ShaderUpdateFlag_ReleasePrevious);
}
