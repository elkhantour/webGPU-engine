#ifndef _MESH_SHADER_C_
#define _MESH_SHADER_C_

#include "backend/ubo.h"
#include "runtime/mesh/core.h"
#include "runtime/shader/core.h"
#include "runtime/shader/shader.h"

/*
  TRANSITIONAL: the legacy texture shader (mesh->shader). Materials live in
  runtime/mesh/material.h.
*/

EXTERN_C_BEGIN

MeshStatus mesh_shader_create(Mesh *, const ShaderCreateDescriptor *);

/* DEPRECATED: Texture / Reflection -> mesh->shader, others -> NULL */
Shader *mesh_shader(Mesh *, const MeshShaderType);
void mesh_set_shader(Mesh *, const MeshShaderType, Shader *);

// view pool (EngineUBO.view): one View binding, picked by dynamic offset
void mesh_shader_bind_mvp(Mesh *, const MeshShaderType, UBO *view);

EXTERN_C_END

#endif
