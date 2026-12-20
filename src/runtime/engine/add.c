#include "add.h"
#include "backend/context.h"
#include "backend/logger.h"
#include "backend/mesh_config.h"
#include "backend/pipeline/render.h"
#include "backend/reflection/draw.h"
#include "backend/render_pass/render_pass.h"
#include "backend/renderer/renderer.h"
#include "backend/resource_manager.h"
#include "backend/shaders/shaders.h"
#include "backend/shadow_map/draw.h"
#include "backend/shadow_map/shadow_map.h"
#include "runtime/engine/engine.h"
#include "runtime/engine/material.h"
#include "runtime/engine/ubo.h"
#include "runtime/helper/add.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/ref_list.h"
#include "runtime/mesh/topology/boundbox.h"
#include "runtime/mesh/topology/topology.h"
#include "runtime/mesh/topology/wireframe.h"
#include "runtime/scene/add.h"
#include "runtime/scene/mesh_cache.h"
#include "runtime/scene/mesh_query.h"
#include "runtime/scene/scene.h"
#include "runtime/scene/stat.h"
#include "runtime/systems/mesh_route_system.h"
#include <stdint.h>

static void engine_add_helper(Engine *, Helper *);
static HelperAddDescriptor engine_helper_desc(Engine *, size_t);

static EngineStatus engine_add_mesh_core(Engine *, Mesh *, const char *,
                                         const RendererMeshConfig *,
                                         const EngineAddFlag);

static void engine_update_shadow_maps(Engine *);

static void wireframe_create_async(MeshTopology *, Mesh *, Renderer *,
                                   JobSystem *);
static void wireframe_worker_start(void *);
static void wireframe_worker_done(void *);

Scene *engine_add_scene(Engine *engine, const SceneCreateDescriptor *desc) {

  if (engine->scenes.count >= ENGINE_SCENE_CAPACITY) {
    logger_add(LoggerFlag_Error, "Engine reached max scene capacity (%lu)",
               (unsigned long)ENGINE_SCENE_CAPACITY);
    return NULL;
  }

  Scene *scene = rem_new_scene();

  if (!scene) {
    logger_add(LoggerFlag_Error,
               "Resource manager unable to provide a new scene.");
    return NULL;
  }

  scene_init(scene, desc);
  engine->scenes.entries[engine->scenes.count++] = scene;

  return scene;
}

// === Shadow ===

/**
   Redraw the shadow maps from every mesh that has the Shadow flag. Called once
   per add/remove (never per mesh), and only in Texture draw mode, which is the
   only one that displays shadows.

   The scene cache must be up to date before calling (mesh_route_system_
   update_mesh / scene_mesh_cache_refresh_all).
 */
void engine_update_shadow_maps(Engine *engine) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  if (renderer->draw_mode != RendererDrawMode_Texture)
    return;

  const MeshRefList *shadow_meshes = NULL;
  const SceneMeshCacheStatus query = scene_mesh_query_with_flags(
      scene, RendererMeshFlag_Shadow, &shadow_meshes);

  // Sync the shadow mesh list with the light/sun/spot RenderPass ?

  if (query != SceneMeshCacheStatus_Success)
    return;

  shadow_map_draw_all(&renderer->shadow_map);
}

// === Helpers ===

static HelperAddDescriptor engine_helper_desc(Engine *engine,
                                              size_t target_index) {
  Scene *scene = engine_get_active_scene(engine);
  return (HelperAddDescriptor){
      .camera = scene->active_camera,
      .viewport = &scene->viewport,
      .target_list_index = target_index,
  };
}

// === Add Light ===
Helper *engine_scene_add_point_light(Engine *engine, PointLightDescriptor *desc,
                                     const LightCreateFlag flag,
                                     PointLight **dest) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  PointLight *light = scene_add_point_light(scene, desc, flag);
  if (light == NULL)
    return NULL;

  if (dest)
    *dest = light;

  // recompute shadow map if render mode
  if (flag & LightCreateFlag_Shadow) {

    ShadowMap *sm = &renderer->shadow_map;
    shadow_map_register_point_light(sm, light);

    if (renderer_draw_mode(renderer) == RendererDrawMode_Texture) {
      ShadowMapLight *light_group = &sm->lights[ShadowMapLightType_Point];
      const size_t index = light_group->caster.point.count - 1;
      shadow_map_draw_point_light(sm, index, NULL);
    }
  }

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, scene->lights.point.count - 1);
  Helper *helper = helper_manager_add_point_light(
      engine_get_helper_manager(engine), light, flag, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

Helper *engine_scene_add_spot_light(Engine *engine, SpotLightDescriptor *desc,
                                    const LightCreateFlag flag,
                                    SpotLight **dest) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  SpotLight *light = scene_add_spot_light(scene, desc, flag);
  if (light == NULL)
    return NULL;

  if (dest)
    *dest = light;

  if (flag & LightCreateFlag_Shadow) {

    ShadowMap *sm = &renderer->shadow_map;
    shadow_map_register_spot_light(sm, light);

    if (renderer_draw_mode(renderer) == RendererDrawMode_Texture) {
      ShadowMapLight *light_group = &sm->lights[ShadowMapLightType_Directional];
      const size_t index = light_group->caster.directional.spot.count - 1;
      shadow_map_draw_spot_light(sm, index, NULL);
    }
  }

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, scene->lights.spot.count - 1);
  Helper *helper = helper_manager_add_spot_light(
      engine_get_helper_manager(engine), light, flag, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

Helper *engine_scene_add_sun_light(Engine *engine, SunLightDescriptor *desc,
                                   const LightCreateFlag flag,
                                   SunLight **dest) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  SunLight *light = scene_add_sun_light(scene, desc, flag);
  if (light == NULL)
    return NULL;

  if (dest)
    *dest = light;

  // recompute shadow map if render mode
  if (flag & LightCreateFlag_Shadow) {

    ShadowMap *sm = &renderer->shadow_map;
    shadow_map_register_sun_light(sm, light);

    if (renderer_draw_mode(renderer) == RendererDrawMode_Texture) {
      ShadowMapLight *light_group = &sm->lights[ShadowMapLightType_Directional];
      const size_t index = light_group->caster.directional.sun.count - 1;
      shadow_map_draw_sun_light(sm, index, NULL);
    }
  }

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, scene->lights.sun.count - 1);
  Helper *helper = helper_manager_add_sun_light(
      engine_get_helper_manager(engine), light, flag, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

Helper *engine_scene_add_ambient_light(Engine *engine,
                                       AmbientLightDescriptor *desc,
                                       AmbientLight **dest) {

  Scene *scene = engine_get_active_scene(engine);

  AmbientLight *light = scene_add_ambient_light(scene, desc);
  if (light == NULL)
    return NULL;

  if (dest)
    *dest = light;

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, scene->lights.ambient.count - 1);
  Helper *helper = helper_manager_add_ambient_light(
      engine_get_helper_manager(engine), light, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

// === Add Probe ===
Helper *
engine_scene_add_probe_reflection_grid(Engine *engine,
                                       ProbeReflectionGridDescriptor *desc,
                                       ProbeReflectionGrid **dest) {

  Scene *scene = engine_get_active_scene(engine);

  ProbeReflectionGrid *grid = scene_add_probe_reflection_grid(scene, desc);
  if (grid == NULL)
    return NULL;

  if (dest)
    *dest = grid;

  const HelperAddDescriptor helper_desc = engine_helper_desc(engine, 0);
  Helper *helper = helper_manager_add_probe_reflection_grid(
      engine_get_helper_manager(engine), grid, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

Helper *
engine_scene_add_probe_reflection_plane(Engine *engine,
                                        ProbeReflectionPlaneDescriptor *desc,
                                        ProbeReflectionPlane **dest) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  // add draw callback if first probe
  if (scene->probes.reflection_plane.count == 0) {

    // TODO: FREE RESOURCE
    RendererDrawPlaneRelfectionData *data =
        calloc(1, sizeof(RendererDrawPlaneRelfectionData));

    if (data != NULL) {
      data->list = &scene->probes.reflection_plane;
      data->renderer = renderer;

      renderer_add_draw_callback(renderer, renderer_draw_plane_reflection,
                                 (void *)data, RendererDrawMode_Texture);
    } else {
      // never register the callback with NULL data: it would crash on draw
      logger_add(LoggerFlag_Error,
                 "Unable to allocate plane reflection draw data.");
    }
  }

  ProbeReflectionPlane *probe = scene_add_probe_reflection_plane(scene, desc);
  if (probe == NULL)
    return NULL;

  if (dest)
    *dest = probe;

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, HELPER_TARGET_UNDEFINED);
  Helper *helper = helper_manager_add_probe_reflection_plane(
      engine_get_helper_manager(engine), probe, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

// === Add Camera ===
Helper *engine_scene_add_camera(Engine *engine,
                                const CameraCreateDescriptor *desc,
                                Camera **dest) {

  Scene *scene = engine_get_active_scene(engine);

  Camera *camera = scene_add_camera(scene, desc);
  if (camera == NULL)
    return NULL;

  if (dest)
    *dest = camera;

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, scene->cameras.count - 1);
  Helper *helper = helper_manager_add_camera(engine_get_helper_manager(engine),
                                             camera, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

// === Add Grid ===
Mesh *engine_add_grid(Engine *engine) {
  // ASSUMED: engine_get_material_manager; was scene_add_grid(scene, manager)
  return helper_manager_add_grid(engine_get_helper_manager(engine),
                                 engine_get_material_manager(engine));
}

/**
   Compared to casual meshes, helpers (lights/ camera) need to follow a more
   specific path when it comes to be added to the scene and especially how
   they are handled for selection.

   Helpers are segmented into:
   1. Items: one mesh each, the visual representation of the entity
   2. Target: the actual data (light, camera, probe)

   As a result, to add them we route their meshes like any other mesh, but
   register them in a different "branch" of the selection system
   (SceneSelectionType_SEM), under the helper's id.
 */
static void engine_add_helper(Engine *engine, Helper *helper) {

  if (helper == NULL)
    return;

  Scene *scene = engine_get_active_scene(engine);

  for (size_t i = 0; i < helper->items.count; i++) {
    Mesh *mesh = helper->items.entries[i].mesh;

    engine_scene_add_mesh_custom(engine, mesh, NULL,
                                 // default configuration for helper meshes
                                 &(RendererMeshConfigDescriptor){
                                     .flags = RendererMeshFlag_Fixed,
                                     .layer = RendererLayer_Default,
                                     .pipeline = engine_mesh_pipeline(mesh),
                                     .draw_mode = RendererDrawMode_All,
                                 },
                                 // Note that we do not add the mesh to ui
                                 // tree since we actually add the whole
                                 // helper id below. Same for the selection.
                                 EngineAddFlag_TreeHide |
                                     EngineAddFlag_Unselectable);

    selection_manager_register_mesh(engine_get_selection_manager(engine), mesh,
                                    helper->id, SelectionType_Helper);
  }

  // EDITORONLY
  if (engine->gui)
    gui_tree_insert(&engine->gui->tree, helper->id);
}

// === Add Mesh ===

typedef struct {
  JobGroup *group;
  MeshTopology src; // read-only view of base topology
  Renderer *renderer;
  Mesh *mesh;
  uint32_t mesh_generation; // detects mesh destroyed/rebuilt meanwhile
} WireframeJob;

// ---- worker thread: pure CPU, no GPU, no logger, no shared mutable state
static void wireframe_worker_start(void *data) {
  WireframeJob *job = data;
  mesh_topology_wireframe_create(&job->src, &job->mesh->topology.wireframe);
}

// ---- main thread: GPU side
static void wireframe_worker_done(void *data) {
  WireframeJob *job = data;
  JobGroup *group = job->group;

  // TODO: mesh was destroyed or rebuilt while we were computing -> discard
  // if (!mesh_is_alive(mesh) || mesh->generation != job->mesh_generation) {
  //   mesh_topology_wireframe_destroy(&job->result);
  //   free(job);
  //   return;
  // }

  mesh_topology_wireframe_upload(&job->mesh->topology.wireframe);

  // free the vertex attribute and index cpu data (else memory overflow)
  vertex_attribute_free_data(&job->mesh->topology.wireframe.attribute);
  vertex_index_free_data(&job->mesh->topology.wireframe.index);

  mesh_route_system_refresh_mesh(job->renderer, job->mesh);

  if (group->remaining == 0)
    free(group);

  free(job);
}

/**
   Build meshes Wireframe shader in each scene list
   Establish pipeline from previously set bind groups
 */
void wireframe_create_async(MeshTopology *src_topo, Mesh *mesh,
                            Renderer *renderer, JobSystem *job_system) {

  JobGroup *wireframe_group = calloc(1, sizeof(JobGroup));
  job_group_init(wireframe_group, 2);

  // Create a worker for the wireframe creation (can be expensive for highpoly)
  WireframeJob *job = calloc(1, sizeof(*job));
  job->group = wireframe_group;
  job->src = *src_topo;
  job->mesh = mesh;
  job->renderer = renderer;
  job->mesh_generation = 0; // TODO: remove it?

  job_system_submit(job_system, wireframe_group, wireframe_worker_start,
                    wireframe_worker_done, job);
}

/**
   Single entry point for adding a mesh. The mesh owns its render config, the
   scene owns the mesh list, and everything else is derived:

     1. config   -> written on the mesh (Hidden flag if added hidden)
     2. scene    -> mesh added to the scene
     3. build    -> shaders/buffers (must precede routing: draw packets copy
                    buffers and bindgroups from the built shader)
     4. route    -> scene cache refresh + insertion in the matching layouts
     5. shadow   -> shadow maps redrawn once, if the mesh casts shadows
     6. editor   -> selection registration + GUI tree

   Note there is no per-batch/per-shader insertion anymore: the router derives
   the layouts of each draw mode from the mesh config and its own shaders.
 */
EngineStatus engine_add_mesh_core(Engine *engine, Mesh *mesh, const char *layer,
                                  const RendererMeshConfig *config,
                                  const EngineAddFlag flag) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);
  JobSystem *job_system = engine_get_job_system(engine);

  /*
     CONFIG:
     the mesh owns its config. "Hide" is just the Hidden flag, so a mesh added
     hidden is simply never routed.
   */
  RendererMeshConfig mesh_config = *config;
  if (flag & EngineAddFlag_Hide)
    mesh_config.flags |= RendererMeshFlag_Hidden;

  mesh_set_render_config(mesh, &mesh_config);
  engine_mesh_default_materials(engine, mesh);

  if (scene_add_mesh(scene, mesh, layer) != SceneStatus_Success) {
    logger_add(LoggerFlag_Error, "Unable to add mesh '%s' to the scene.",
               mesh->name);
    return EngineStatus_UnfoundEntity;
  }

  scene_layer_set_insert_mesh(&scene->layers,
                              layer ? layer : SCENE_LAYER_DEFAULT, mesh);

  if ((mesh->render_config.flags & RendererMeshFlag_Fixed) == 0) {
    MeshTopologyWireframe *wireframe = &mesh->topology.wireframe;
    MeshTopology base = mesh_topology_base(mesh);
    MeshTopology boundbox = mesh_topology_boundbox(mesh);

    mesh_topology_boundbox_compute_bound(&mesh->topology.base, mesh->model,
                                         &mesh->topology.boundbox);
    mesh_topology_boundbox_create(&mesh->topology.base, mesh->model,
                                  &mesh->topology.boundbox);

    // load boundbox as default, before wireframe gets loaded
    mesh_topology_wireframe_override(wireframe, &boundbox);
    wireframe_create_async(&base, mesh, renderer, job_system);
  }

  mesh_ubo_bind(mesh, engine->ubo.mesh, MeshUBO_Mesh);

  mesh_route_system_update_mesh(scene, renderer, mesh);

  SelectionType selection_type = SelectionType_Mesh;
  if (mesh_config.flags & RendererMeshFlag_Shadow) {
    engine_update_shadow_maps(engine);
    selection_type = SelectionType_MeshShadow;
  }

  if ((EngineAddFlag_Unselectable & flag) == 0)
    selection_manager_register_mesh(engine_get_selection_manager(engine), mesh,
                                    mesh->id, selection_type);

  if (engine_get_gui(engine) && (flag & EngineAddFlag_TreeHide) == 0 &&
      mesh->parent == NULL)
    gui_tree_insert(&engine_get_gui(engine)->tree, mesh->id);

  return EngineStatus_Success;
}

/*
   Automatically map the renderer config from the mesh pipeline.
   The pipelines of the other draw modes (solid/wireframe/boundbox) are derived
   by the router from the mesh's own shaders, so one add is enough.
 */
EngineStatus engine_scene_add_mesh(Engine *engine, Mesh *mesh,
                                   const char *layer,
                                   const EngineAddFlag flag) {

  const RenderPipelineType pipeline = engine_mesh_pipeline(mesh);

  const RendererMeshConfig *config =
      renderer_mesh_config_from_pipeline(pipeline);
  if (config == NULL) {
    logger_add(LoggerFlag_Error,
               "Unable to add mesh '%s': no mesh config matches its pipeline.",
               mesh->name);
    return EngineStatus_UnfoundEntity;
  }

  return engine_add_mesh_core(engine, mesh, layer, config, flag);
}

/*
  Manually Define the mesh Renderer config. The descriptor is still looked up
  among the presets, because the layouts are generated from them: a config
  outside the presets would be routed to no layout.
 */
EngineStatus
engine_scene_add_mesh_custom(Engine *engine, Mesh *mesh, const char *layer,
                             const RendererMeshConfigDescriptor *desc,
                             const EngineAddFlag flag) {

  // validate BEFORE touching the scene
  const RendererMeshConfig *config = renderer_mesh_config_from_descriptor(desc);

  if (config == NULL) {
    logger_add(LoggerFlag_Error,
               "Unable to locate the configured preset for mesh '%s', make "
               "sure the configuration matches with one in the presets.",
               mesh->name);
    return EngineStatus_UnfoundEntity;
  }

  return engine_add_mesh_core(engine, mesh, layer, config, flag);
}

// === Remove Mesh ===

/**
   The layouts hold draw packets that point to the mesh (and to its buffers and
   bindgroups), so a mesh must be unrouted from every layout BEFORE it is
   removed from the scene and destroyed.
 */
EngineStatus engine_scene_remove_mesh(Engine *engine, Mesh *mesh) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  const bool casts_shadow =
      (mesh->render_config.flags & RendererMeshFlag_Shadow) != 0;

  mesh_route_system_unroute_mesh(scene, renderer, mesh);
  mesh_ubo_unbind(mesh, engine->ubo.mesh, MeshUBO_Mesh);
  scene_remove_mesh(scene, mesh);

  if (casts_shadow) {
    scene_mesh_cache_refresh_all(&scene->mesh_cache);
    engine_update_shadow_maps(engine);
  }

  return EngineStatus_Success;
}

EngineStatus engine_scene_remove_mesh_ref_list(Engine *engine,
                                               MeshRefList *list) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  bool casts_shadow = false;
  for (size_t i = 0; i < list->count; i++) {
    Mesh *mesh = list->entries[i];
    casts_shadow |= (mesh->render_config.flags & RendererMeshFlag_Shadow) != 0;
    mesh_route_system_unroute_mesh(scene, renderer, mesh);
    mesh_ubo_unbind(mesh, engine->ubo.mesh, MeshUBO_Mesh);
  }

  scene_remove_mesh_ref_list(scene, list);

  if (casts_shadow) {
    scene_mesh_cache_refresh_all(&scene->mesh_cache);
    engine_update_shadow_maps(engine);
  }

  return EngineStatus_Success;
}
