#include "wireframe.h"

#include <string.h>

#include "backend/shaders/core.h"
#include "backend/shaders/include/bind_layouts.h"
#include "runtime/geometry/line/core.h"
#include "runtime/material/uniform.h"
#include "runtime/mesh/core.h"
#include "runtime/mesh/topology/core.h"
#include "runtime/mesh/topology/wireframe.h"
#include "runtime/pipeline/render.h"

/**
   Setup a wireframe mesh with the given vertex/index attributes and color.
   Since gizmo is part of the Fixed pipeline. It's necessary to :
   1. call mesh wireframe topology manually
   2. set override topology wireframe

   For the casual pipeline ('lit' and 'unlit' meshes), the wireframe is
   automatically handled during the scene build scene.
   However since here gizmo are part of the fixed pipeline, it's the developer
   responsibility to handle the wireframe generation as well as the overriden
   topology/shader to be rendered all the time.
 */
void sem_create_wireframe(Mesh *mesh,
                          const SEMCreateWireframeDescriptor *desc) {

  // create mesh from vertex/index attributes
  mesh_create(mesh, &(MeshCreateDescriptor){
                        .index = *desc->index,
                        .vertex = *desc->vertex,
                        .name = desc->name,
                    });

  // generate wirerfame topology
  MeshTopology base_topo = mesh_topology_base(mesh);
  MeshTopologyWireframe *wireframe_topo = &mesh->topology.wireframe;
  mesh_topology_wireframe_create(&base_topo, wireframe_topo);

  // set wireframe shader
  // FIXME mesh_shader_create(
  //    mesh, &(ShaderCreateDescriptor){
  //              .name = "SEM wireframe shader",
  //              .pipeline = std_render_pipeline(RenderPipelineType_Line),
  //          });

  WireframeMaterialUniform line = {.thickness = LINE_THICKNESS_BASE};
  memcpy(line.color, desc->color, sizeof(vec4));
  // FIXME shader_update_uniform_data(mesh_shader(mesh, MeshShaderType_Texture),
  //                            MATERIAL_GROUP, 0, &line,
  //                            ShaderUpdateFlag_None);

  // set override topology and shader as wireframe
  mesh_topology_set_override(mesh, mesh_topology_wireframe(mesh));
}

/*
  Generic highligh function for all SEM Wireframes objects
 */
void sem_wireframe_select_callback(SEMHighlightCallback *desc) {

  // FIXME Shader *shader = mesh_shader(desc->sem->mesh,
  // MeshShaderType_Texture);

  WireframeMaterialUniform line = {
      .color = {1.0f, 0.0f, 0.0f, 1.0f},
      .thickness = LINE_THICKNESS_STRONG,
  };
  // FIXME shader_update_uniform_data(shader, MATERIAL_GROUP, 0, &line,
  //                           ShaderUpdateFlag_None);
}

void sem_wireframe_deselect_callback(SEMHighlightCallback *desc) {

  // FIXME Shader *shader = mesh_shader(desc->sem->mesh,
  // MeshShaderType_Texture);

  WireframeMaterialUniform line = {
      .color = {0.0f, 0.0f, 0.0f, 1.0f},
      .thickness = LINE_THICKNESS_BASE,
  };
  // FIXME
  //shader_update_uniform_data(shader, MATERIAL_GROUP, 0, &line,
  //                           ShaderUpdateFlag_None);
}
