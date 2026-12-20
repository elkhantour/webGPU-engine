#include "glass.h"

#include "../include/mesh.h"
#include "../include/primitive.h"
#include "../include/reflection.h"
#include "../include/resource_manager.h"

void example_glass_probe_grid(Engine *engine, bool debug) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  Helper *grid_probe =
      engine_scene_add_probe_reflection_grid(engine,
                                             &(ProbeReflectionGridDescriptor){
                                                 .count = {3, 3, 3},
                                                 .scale = {30.0f, 30.0f, 30.0f},
                                             },
                                             NULL);

  Mesh *mesh = rem_new_mesh();

  Primitive prim = primitive_icosphere();

  mesh_create_primitive(mesh, &(MeshCreatePrimitiveDescriptor){
                                  .primitive = &prim,
                                  .name = "Glass Probe Sphere",
                              });

  // FIXME
  // mesh_shader_create(mesh, &(ShaderCreateDescriptor){
  //                              .pipeline = std_render_pipeline(
  //                                  RenderPipelineType_GlassProbeGrid),
  //                              .name = "Glass Probe Sphere",
  //                          });

  mesh_set_position(mesh, (vec3){0.0f, 6.0f, 0.0f});
  mesh_set_rotation(mesh, (vec3){180.0f, 0.0f, 0.0f});
  mesh_set_scale(mesh, (vec3){3.0f, 3.0f, 3.0f});

  engine_scene_add_mesh(engine, mesh, NULL, EngineAddFlag_None);

  // TODO: Put this in the scene build for automation ?

  // link glass settings
  // FIXME
  // shader_update_uniform_data(mesh_shader(mesh, MeshShaderType_Texture), 1, 0,
  //                           &(GlassUniform){
  //                               .color = {1.0f, 1.0f, 1.0f, 1.0f},
  //                               .frost_scale = 80.0f,
  //                               .frost_strength = 10.0f,
  //                               .roughness = 0.145f,
  //                           },
  //                           ShaderUpdateFlag_None);

  // link probe lists (position, radius)
  // FIXME
  // Shader *shader = mesh_shader(mesh, MeshShaderType_Texture);
  // shader_update_uniform_buffer(shader,
  //                             shader_pipeline(shader)->bindings.probe->group,
  //                             shader_pipeline(shader)->bindings.probe->list,
  //                             ubo_buffer_handle(scene->ubo,
  //                             UBOType_ProbeList), 0,
  //                             ShaderUpdateFlag_ReleasePrevious);

  // link probe color texture
  // FIXME
  // shader_update_texture_view(
  //    mesh_shader(mesh, MeshShaderType_Texture),
  //    shader_pipeline(shader)->bindings.probe->group,
  //    shader_pipeline(shader)->bindings.probe->reflection_grid_texture,
  //    scene->probes.reflection_probe.pass.color.attachment.view,
  //    TEXTURE_FORMAT_OFFSCREEN, ShaderUpdateFlag_ReleasePrevious);

  // DELETEME (linked in scene add directly ??)
  // FIXME
  // shader_update_texture_view(
  //    mesh_shader(mesh, MeshShaderType_Texture),
  //    shader_pipeline(shader)->bindings.probe->group,
  //    shader_pipeline(shader)->bindings.probe->skybox_texture,
  //    scene_environment_skybox(&scene->environment)->view,
  //    TEXTURE_FORMAT_OFFSCREEN, ShaderUpdateFlag_ReleasePrevious);

  ProbeReflectionListDebug debug_options = {
      .scene_debug = &scene->debug,
      .max_views = 16,
  };

  // DELETEME ?
  probe_reflection_grid_list_draw(renderer,
                                  (void *)&scene->probes.reflection_probe);
}

void example_glass_probe_plane(Engine *engine, bool debug) {

  const float scale = 20.0f;

  ProbeReflectionPlane *plane;
  Helper *plane_probe = engine_scene_add_probe_reflection_plane(
      engine,
      &(ProbeReflectionPlaneDescriptor){
          .far = 100.0f,
          .near = 0.1f,
          .normal = {0.0f, 1.0f, 0.0f},
          .scale = {scale + 5.0f, scale + 5.0f, scale + 5.0f},
          .distance = 3.0f,
          .camera = engine_get_active_scene(engine)->active_camera,
      },
      &plane);

  Mesh *mesh = rem_new_mesh();
  Primitive prim = primitive_plane();

  mesh_create_primitive(mesh, &(MeshCreatePrimitiveDescriptor){
                                  .primitive = &prim,
                                  .name = "Glass Probe Plane",
                              });

  // FIXME
  // mesh_shader_create(mesh, &(ShaderCreateDescriptor){
  //                             .pipeline = std_render_pipeline(
  //                                 RenderPipelineType_GlassProbePlane),
  //                             .name = "Glass Probe Plane",
  //                         });

  mesh_set_position(mesh, (vec3){0.0f, 0.2f, 0.0f});
  mesh_set_rotation(mesh, (vec3){180.0f, 0.0f, 0.0f});
  mesh_set_scale(mesh, (vec3){scale, scale, scale});

  engine_scene_add_mesh(engine, mesh, NULL, EngineAddFlag_None);

  // link glass settings
  // FIXME
  // shader_update_uniform_data(mesh_shader(mesh, MeshShaderType_Texture), 1, 0,
  //                           &(GlassUniform){
  //                               .color = {1.0f, 1.0f, 1.0f, 1.0f},
  //                               .frost_scale = 20.0f,
  //                               .frost_strength = 2.0f,
  //                               .roughness = 0.145f,
  //                           },
  //                           ShaderUpdateFlag_None);
  // link UBO
  // FIXME
  // Shader *shader = mesh_shader(mesh, MeshShaderType_Texture);
  //  shader_update_uniform_buffer(
  //     shader, shader_pipeline(shader)->bindings.probe->group,
  //     shader_pipeline(shader)->bindings.probe->list,
  //     ubo_buffer_handle(engine_get_active_scene(engine)->ubo,
  //                       UBOType_ProbeList),
  //     0, ShaderUpdateFlag_ReleasePrevious);

  // FIXME mesh_shader_texture_bind_probe(mesh, plane,
  //                               engine_get_active_scene(engine)->ubo);
}
