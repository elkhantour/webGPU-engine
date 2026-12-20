#include "engine.h"
#include "backend/compute/compute.h"
#include "backend/compute/kawase.h"
#include "backend/context.h"
#include "backend/job_system.h"
#include "backend/logger.h"
#include "backend/mesh_config.h"
#include "backend/pipeline/render.h"
#include "backend/reflection/draw.h"
#include "backend/reflection/reflection.h"
#include "backend/render_pass/render_pass.h"
#include "backend/renderer/renderer.h"
#include "backend/resource_manager.h"
#include "backend/shaders/include/bind_layouts.h"
#include "backend/shaders/include/commons.h"
#include "backend/shaders/include/pbr.h"
#include "backend/shaders/shaders.h"
#include "backend/shadow_map/draw.h"
#include "backend/shadow_map/shadow_map.h"
#include "backend/std_resources/samplers.h"
#include "backend/std_resources/textures.h"
#include "backend/ubo.h"
#include "runtime/debug/debug.h"
#include "runtime/engine/add/add.h"
#include "runtime/engine/event.h"
#include "runtime/engine/material.h"
#include "runtime/engine/ubo.h"
#include "runtime/helper/add.h"
#include "runtime/helper/helper.h"
#include "runtime/light/list.h"
#include "runtime/material/material.h"
#include "runtime/material/uniform.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/topology/topology.h"
#include "runtime/probe/uniform.h"
#include "runtime/scene/add.h"
#include "runtime/scene/environment/environment.h"
#include "runtime/scene/mesh_query.h"
#include "runtime/scene/scene.h"
#include "runtime/selection/selection.h"
#include "runtime/systems/scene_system.h"
#include "runtime/view/uniform.h"
#include <stdint.h>

static inline void engine_init_reflection_pass(ProbeList *, Renderer *,
                                               Scene *);
static inline void engine_init_gizmo(Engine *, Gizmo *);
static inline void engine_sync_environment_bindgroup(Engine *, Scene *);

/**
   Initialize the engine with default values
 */
EngineStatus engine_init(Engine *engine) {

  memset(engine, 0, sizeof(Engine));

  Renderer *renderer;

  // === Renderer ===
  engine->renderer = rem_new_renderer();
  renderer_create(engine_renderer(engine),
                  &(RendererCreateDescriptor){
                      .background = (WGPUColor){0.14f, 0.14f, 0.14f, 1.0f},
                      .dpi = 1.0,
                  });
  renderer_create_buckets(engine_renderer(engine));
  renderer = engine_renderer(engine);

  // === Job System ===
  engine->job_system = rem_new_job_system();
  job_system_init(engine->job_system, 1);

  // === UBO pools (view, environment) + materials (after the pipelines) ===
  engine_ubo_init(&engine->ubo);

  // create shared view bindgroup
  engine->bindgroups.views = ubo_create_bindgroup(
      engine->ubo.view, ViewUBO_View, &mvp_layout, SCENE_GROUP);

  material_manager_init(engine_material_manager(engine));

  // === Scene and Selection system
  Scene *scene;
  scene = engine_add_scene(engine, &(SceneCreateDescriptor){
                                       .ubo = &engine->ubo,
                                       .viewport =
                                           &(ViewportCreateDescriptor){
                                               .fov = 32.0f,
                                               .near_clip = 0.1f,
                                               .far_clip = 100.0f,
                                           },
                                   });
  engine_set_active_scene(engine, scene);
  engine_event_register(engine);

  selection_manager_init(engine_selection_manager(engine),
                         &(SelectionManagerDescriptor){
                             .gizmo = &engine->gizmo,
                             .helpers = engine_helper_manager(engine),
                             .renderer = engine_renderer(engine),
                             .materials = engine_material_manager(engine),
                             .scene = engine_active_scene(engine),
                         });

  helper_manager_init(engine_helper_manager(engine),
                      engine_material_manager(engine),
                      theme_icon_atlas(&g_theme));

  debug_manager_init(engine_debug_manager(engine),
                     engine_material_manager(engine));

  // === GUI ===
  engine->gui = rem_new_gui();
  gui_init(engine_gui(engine),
           &(GuiDescriptor){
               .active_scene = scene,
               .renderer = renderer,
               .theme = &g_theme,
               .dpi = context_dpi(),
               .selection = engine_selection_manager(engine),
               .helpers = engine_helper_manager(engine),
               .ubo = engine_ubo(engine),
           });

  // === Loop Callbacks ===

  // clang-format off
    renderer_add_draw_callback(renderer,
                               engine_ubo_draw_callback,
			       (void *)&engine->ubo,
                               RendererDrawMode_All);

    renderer_add_draw_callback(renderer,
                               material_manager_draw_callback,
			       (void *)engine_material_manager(engine),
                               RendererDrawMode_All);

    renderer_add_draw_callback(renderer,
			       renderer_draw_bucket_callback,
			       (void *)engine_renderer(engine),
			       RendererDrawMode_All);

    renderer_add_draw_callback(renderer,
			       gui_draw_callback,
			       (void *)engine_gui(engine),
                               RendererDrawMode_All);

    renderer_add_draw_callback(renderer,
			       job_system_draw_callback,
			       (void *)engine->job_system,
                               RendererDrawMode_All);
  // clang-format on

  Mesh *grid = helper_manager_add_grid(engine_helper_manager(engine),
                                       engine_material_manager(engine));

  engine_scene_add_mesh(engine, grid, NULL,
                        EngineAddFlag_Unselectable | EngineAddFlag_TreeHide);

  shadow_map_init(&renderer->shadow_map, &(ShadowMapInitDescriptor){
                                             .lights = &scene->lights,
                                             .profiler = &renderer->profiler,
                                         });

  engine_init_reflection_pass(&scene->probes, engine_renderer(engine), scene);

  ao_bake_init(&engine_renderer(engine)->texture.ambient_occlusion,
               &(AOBakeInitDescriptor){
                   .size = AO_TEXTURE_RESOLUTION,
                   .layer_count = AO_LAYER_COUNT,
               });

  engine_init_gizmo(engine, &engine->gizmo);
  scene_system_set_draw_mode(scene, engine_renderer(engine),
                             RendererDrawMode_Solid);

  return EngineStatus_Success;
}

EngineStatus engine_destroy(Engine *engine) {

  // TODO
  ubo_destroy(engine->ubo.environment);
  ubo_destroy(engine->ubo.view);
  ubo_destroy(engine->ubo.mesh);

  selection_manager_init(engine_selection_manager(engine),
                         &(SelectionManagerDescriptor){
                             .gizmo = &engine->gizmo,
                             .helpers = engine_helper_manager(engine),
                             .renderer = engine_renderer(engine),
                             .materials = engine_material_manager(engine),
                             .scene = engine_active_scene(engine),
                             .ubo = engine_ubo(engine),
                         });

  helper_manager_destroy(engine_helper_manager(engine),
                         engine_material_manager(engine));

  debug_manager_destroy(engine_debug_manager(engine),
                        engine_material_manager(engine));

  for (uint8_t i = 0; i < engine->scenes.count; i++)
    scene_destroy(engine->scenes.entries[i]);

  wgpuBindGroupRelease(engine->bindgroups.views);
  wgpuBindGroupRelease(engine->bindgroups.environments);

  memset(engine, 0, sizeof(*engine));

  return EngineStatus_Success;
}

EngineStatus engine_set_active_scene(Engine *engine, Scene *scene) {

  for (uint8_t i = 0; i < engine->scenes.count; i++) {
    if (engine->scenes.entries[i] == scene) {
      engine->scenes.active = i;
      engine_sync_environment_bindgroup(engine, scene);
      selection_manager_set_scene(engine_selection_manager(engine), scene);

      // bind scene view and environment to render passes
      Scene *active_scene = engine_active_scene(engine);

      const UBOSlot *view_slot = &active_scene->view;
      const uint32_t view_offset =
          ubo_offset(engine->ubo.view, ViewUBO_View, view_slot->id);

      const UBOSlot *env_slot = &active_scene->environment.ubo_slot;

      renderer_update_mesh_passes_views_env_bindgroup(
          engine_renderer(engine), engine->bindgroups.views, view_offset,
          engine->bindgroups.environments);

      return EngineStatus_Success;
    }
  }

  logger_add(LoggerFlag_Warning, "Attempting to set active a scene that does "
                                 "not belong to the targeted engine.");

  return EngineStatus_UnfoundEntity;
}

void engine_sync_environment_bindgroup(Engine *engine, Scene *scene) {

  ShadowMap *shadow_map = &engine_renderer(engine)->shadow_map;
  UBO *environment = engine->ubo.environment;

  WGPUBuffer env_buffer =
      ubo_buffer_handle(engine->ubo.environment, EnvironmentUBO_Environment);

  uint32_t env_offset =
      ubo_offset(engine->ubo.environment, EnvironmentUBO_Environment,
                 scene->environment.ubo_slot.id);

  WGPUBuffer light_buffer =
      ubo_buffer_handle(engine->ubo.environment, EnvironmentUBO_LightList);

  WGPUBuffer probe_buffer =
      ubo_buffer_handle(engine->ubo.environment, EnvironmentUBO_ProbeList);

  WGPUTextureView skybox = scene->environment.skybox.view;

  // TODO make a method for attachvement view getter
  WGPUTextureView reflection_plane =
      scene->probes.reflection_plane.pass.color.attachment.view;
  WGPUTextureView reflection_probe =
      scene->probes.reflection_probe.pass.color.attachment.view;

#ifdef RENDER_SHADOW_AS_COLOR
  WGPUTextureView shadow_map_point =
      shadow_map_color_view(shadow_map, ShadowMapLightType_Point);
  WGPUTextureView shadow_map_directional =
      shadow_map_color_view(shadow_map, ShadowMapLightType_Directional);
#else
  WGPUTextureView shadow_map_point =
      shadow_map_depth_view(shadow_map, ShadowMapLightType_Point);

  WGPUTextureView shadow_map_directional =
      shadow_map_depth_view(shadow_map, ShadowMapLightType_Directional);
#endif

  WGPUBindGroupLayout layout = wgpuDeviceCreateBindGroupLayout(
      context_device(), &pbr_lighting_bind_group);

  engine->bindgroups.environments = wgpuDeviceCreateBindGroup(
      context_device(),
      &(WGPUBindGroupDescriptor){
          .label = "Engine Environment Bindgroup",
          .layout = layout,
          .entryCount = 10,
          .entries =
              (WGPUBindGroupEntry[]){
                  {
                      .binding = 0,
                      .buffer = env_buffer,
                      .offset = env_offset,
                      .size = sizeof(SceneEnvironmentUniform),
                  },
                  {
                      .binding = 1,
                      .buffer = light_buffer,
                      .offset = 0,
                      .size = sizeof(LightListUniform),
                  },
                  {
                      .binding = 2,
                      .buffer = probe_buffer,
                      .offset = 0,
                      .size = sizeof(ProbeListUniform),
                  },
                  {
                      .binding = 3,
                      .textureView =
                          std_texture_view(TextureViewType_DepthCubeArray),
                  },
                  {
                      .binding = 4,
                      .textureView =
                          std_texture_view(TextureViewType_Depth2DArray),
                  },
                  {
                      .binding = 5,
                      .sampler = std_sampler(SamplerType_Depth),
                  },
                  {
                      .binding = 6,
                      .textureView =
                          std_texture_view(TextureViewType_Float2DArray),
                  },
                  {
                      .binding = 7,
                      .textureView =
                          std_texture_view(TextureViewType_FloatCubeArray),
                  },
                  {
                      .binding = 8,
                      .textureView =
                          std_texture_view(TextureViewType_FloatCube),
                  },
                  {
                      .binding = 9,
                      .sampler = std_sampler(SamplerType_Linear),
                  },
              },
      });

  wgpuBindGroupLayoutRelease(layout);
}

void engine_init_reflection_pass(ProbeList *list, Renderer *renderer,
                                 Scene *scene) {
  const MeshRefList *reflective_mesh_lists;
  scene_mesh_query_from_pipeline(scene, RenderPipelineType_Reflection,
                                 &reflective_mesh_lists);

  RenderPassBucketListDescriptor reflection_draw_list = {
      .count = reflective_mesh_lists->count,
  };

  for (uint8_t i = 0; i < reflective_mesh_lists->count; i++)
    reflection_draw_list.entries[i] = (RenderPassBucketDescriptor){
        .pipeline = RenderPipelineType_Reflection,
        .topology = MeshTopologyType_Base,
        .type = RenderPassBucketType_Material,
        .material = MeshMaterial_Texture,
        .any_pipeline = true, // every textured mesh is reflected
    };

  // grid reflection
  renderer_probe_reflection_create_pass(
      renderer, &list->reflection_probe.pass,
      &(RendererProbeReflectionDescriptor){
          .layer_count =
              PROBE_REFLECTION_LIST_MAX_COUNT * PROBE_REFLECTION_VIEW_COUNT,
          .draw_list = &reflection_draw_list,
          .multisample = PipelineMultisampleCount_1x,
          .resolution = TextureResolution_512,
          .view_dimension = WGPUTextureViewDimension_CubeArray,
      });

  // plane relfection
  renderer_probe_reflection_create_pass(
      renderer, &list->reflection_plane.pass,
      &(RendererProbeReflectionDescriptor){
          .layer_count = PROBE_REFLECTION_PLANE_LIST_LAYER_COUNT,
          .draw_list = &reflection_draw_list,
          .multisample = PipelineMultisampleCount_1x,
          .resolution = TextureResolution_512,
          .view_dimension = WGPUTextureViewDimension_2DArray,
      });

  compute_pass_kawase_create(
      &list->reflection_plane.kawase,
      &(ComputePassDescriptor){
          .label = "Plane Reflection Kawase Pass",
          .source_texture = list->reflection_plane.pass.color.texture,
      });
}

// Create transform gizmos and add them to editor gizmo
void engine_init_gizmo(Engine *engine, Gizmo *gizmo) {
  Scene *scene = engine_active_scene(engine);

  gizmo_create(gizmo, engine_material_manager(engine));

  for (size_t i = 0; i < GIZMO_MODE_COUNT; i++) {
    for (size_t j = 0; j < gizmo->handles[i].count; j++) {
      Mesh *mesh = gizmo->handles[i].entries[j];
      engine_scene_add_mesh_custom(engine, mesh, SCENE_LAYER_GIZMO,
                                   &(RendererMeshConfigDescriptor){
                                       .layer = RendererLayer_Gizmo,
                                       .flags = RendererMeshFlag_Fixed,
                                       .pipeline = RenderPipelineType_Unlit,
                                       .draw_mode = RendererDrawMode_All,
                                   },
                                   EngineAddFlag_Hide |
                                       EngineAddFlag_Unselectable |
                                       EngineAddFlag_TreeHide);
    }
  }
}
