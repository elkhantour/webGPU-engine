#include "backend/mesh_builder.h"
#include "backend/job_system.h"
#include "backend/renderer/core.h"
#include "backend/shaders/include/bind_layouts.h"
#include "backend/shadow_map/core.h"
#include "backend/std_resources/textures.h"
#include "backend/ubo.h"
#include "runtime/engine/core.h"
#include "runtime/geometry/line/core.h"
#include "runtime/geometry/vertex/attribute.h"
#include "runtime/geometry/vertex/index.h"
#include "runtime/mesh/core.h"
#include "runtime/mesh/shader/core.h"
#include "runtime/mesh/shader/texture.h"
#include "runtime/mesh/topology/boundbox.h"
#include "runtime/mesh/topology/wireframe.h"
#include "runtime/pipeline/render.h"
#include "runtime/scene/environment/core.h"
#include "runtime/systems/mesh_route_system.h"

// Materials are shared and engine-owned: the builder only makes topologies,
// plus the bindings of the legacy texture shader (mesh->shader) if any.
static inline void build_mesh_texture(Scene *, Mesh *, ShadowMap *,
                                      const RendererMeshFlag);
static inline void build_mesh_wireframe(Scene *, Mesh *, Renderer *,
                                        JobSystem *);
static inline void build_mesh_boundbox(Scene *, Mesh *);

/**
   Build the mesh according to the current scene rendere mode and pipeline in
   which the mesh will be added to.
 */
RendererStatus renderer_build_mesh(Renderer *renderer, Scene *scene,
                                   JobSystem *job_system, Mesh *mesh,
                                   const RendererMeshFlag flag) {

  // bounds for collisions, culling and the boundbox topology
  mesh_topology_boundbox_compute_bound(&mesh->topology.base, mesh->model,
                                       &mesh->topology.boundbox);

  build_mesh_texture(scene, mesh, &renderer->shadow_map, flag);

  // only for dynamic meshes
  if ((flag & RendererMeshFlag_Fixed) == 0) {
    build_mesh_boundbox(scene, mesh);
    build_mesh_wireframe(scene, mesh, renderer, job_system);
  }

  return RendererStatus_Success;
}

/**
  ▗▄▄▖ ▗▖ ▗▖▗▄▄▄▖▗▖   ▗▄▄▄ ▗▄▄▄▖▗▄▄▖  ▗▄▄▖
  ▐▌ ▐▌▐▌ ▐▌  █  ▐▌   ▐▌  █▐▌   ▐▌ ▐▌▐▌
  ▐▛▀▚▖▐▌ ▐▌  █  ▐▌   ▐▌  █▐▛▀▀▘▐▛▀▚▖ ▝▀▚▖
  ▐▙▄▞▘▝▚▄▞▘▗▄█▄▖▐▙▄▄▖▐▙▄▄▀▐▙▄▄▖▐▌ ▐▌▗▄▄▞▘

   Build meshes Texture shader in each scene list
   Establish pipeline from previously set bind groups
 */
void build_mesh_texture(Scene *scene, Mesh *mesh, ShadowMap *shadow_map,
                        const RendererMeshFlag flags) {

#ifdef VERBOSE_BUILDING_PHASE
  logger_add(LoggerFlag_MeshBuild, "Texture %s", mesh->name);
#endif

  if (mesh->material[MeshMaterial_Texture]->type != Material_Pbr)
    return;

  UBO *view = scene->ubo->view;
  UBO *environment = scene->ubo->environment;

  /*
  TODO: For now although we use a hash based pipeline routing it is still a
  pre-configured 1 to 1 configuration where 1 renderer pipeline = 1
  configuration. In the future make it more versatile by creating the
  configuration on the fly.

  In this case we need to retrieve the renderer batch configuration to get the
  pipeline configuration flags as to determine if we need to bind lights,
  shadow maps or reflections relative resources.
 */

  WGPUTextureView skybox = std_texture_view(TextureViewType_FloatCube);
  WGPUTextureView reflection_plane =
      std_texture_view(TextureViewType_Float2DArray);
  WGPUTextureView reflection_probe =
      std_texture_view(TextureViewType_FloatCubeArray);
  WGPUTextureView shadow_map_point =
      std_texture_view(TextureViewType_FloatCubeArray);
  WGPUTextureView shadow_map_directional =
      std_texture_view(TextureViewType_Float2DArray);

  if (RendererMeshFlag_Reflection & flags) {

    // mesh_shader_texture_update_environment(
    //     mesh, scene->environment.skybox.view,
    //     (SceneEnvironmentUniform *)scene->environment.ubo_slot.uniform,
    //     environment);

    // mesh_shader_texture_update_probes(
    //     mesh, scene->probes.reflection_plane.pass.color.attachment.view,
    //     scene->probes.reflection_probe.pass.color.attachment.view,
    //     environment);

    skybox = scene->environment.skybox.view;
    // TODO make a method for attachvement view getter
    reflection_plane =
        scene->probes.reflection_plane.pass.color.attachment.view;
    reflection_probe =
        scene->probes.reflection_probe.pass.color.attachment.view;
  }

  if (RendererMeshFlag_Lit & flags) {

    mesh_shader_texture_update_lights(mesh, MeshShaderType_Texture,
                                      environment);
  }

  if (RendererMeshFlag_Shadow & flags) {

#ifdef RENDER_SHADOW_AS_COLOR
    shadow_map_point =
        shadow_map_color_view(shadow_map, ShadowMapLightType_Point);
    shadow_map_directional =
        shadow_map_color_view(shadow_map, ShadowMapLightType_Directional);
#else
    WGPUTextureView point_view =
        shadow_map_depth_view(shadow_map, ShadowMapLightType_Point);

    shadow_map_depth_view(shadow_map, ShadowMapLightType_Directional);
#endif

    // DELETEME mesh_shader_texture_update_shadow_maps(mesh, point_view,
    // dir_view); the shadow pass draws it by flag (RendererMeshFlag_Shadow)
  }
}

typedef struct {
  Scene *scene;
  Mesh *mesh;
  Renderer *renderer;
  JobGroup *group;
  MeshTopology src;             // read-only view of base topology
  MeshTopologyWireframe result; // worker writes here, NOT into the mesh
  uint32_t mesh_generation;     // detects mesh destroyed/rebuilt meanwhile
} WireframeJob;

static void wireframe_worker_start(void *data);
static void wireframe_worker_done(void *data);

// ---- worker thread: pure CPU, no GPU, no logger, no shared mutable state
static void wireframe_worker_start(void *data) {
  WireframeJob *job = data;
  mesh_topology_wireframe_create(&job->src, &job->result);
}

// ---- main thread: GPU side
static void wireframe_worker_done(void *data) {
  WireframeJob *job = data;
  JobGroup *group = job->group;
  Mesh *mesh = job->mesh;
  Scene *scene = job->scene;
  Renderer *renderer = job->renderer;

  // TODO: mesh was destroyed or rebuilt while we were computing -> discard
  // if (!mesh_is_alive(mesh) || mesh->generation != job->mesh_generation) {
  //   mesh_topology_wireframe_destroy(&job->result);
  //   free(job);
  //   return;
  // }

  mesh->topology.wireframe = job->result; // adopt the result

  mesh_topology_wireframe_upload(&mesh->topology.wireframe);

  // free the vertex attribute and index cpu data (else memory overflow)
  MeshTopology topo = mesh_topology_wireframe(mesh);
  vertex_attribute_free_data(topo.attribute);
  vertex_index_free_data(topo.index);

  // refresh mesh in render pass cause we updated it's vertex/index buffer
  mesh_route_system_refresh_mesh(renderer, mesh);

  if (group->remaining == 0)
    free(group);

  free(job);
}

/**
   Build meshes Wireframe shader in each scene list
   Establish pipeline from previously set bind groups
 */
void build_mesh_wireframe(Scene *scene, Mesh *mesh, Renderer *renderer,
                          JobSystem *job_system) {

#ifdef VERBOSE_BUILDING_PHASE
  logger_add(LoggerFlag_MeshBuild, "Wireframe %s", mesh->name);
#endif

  // create wireframe topology
  MeshTopology src_topo = mesh_topology_base_vertex(&mesh->topology.base);
  MeshTopologyWireframe *dest_topo = &mesh->topology.wireframe;

  // use boundbox as placeholder prior the wireframe topoly is created
  vertex_attribute_copy(&mesh->topology.boundbox.attribute,
                        &mesh->topology.wireframe.attribute);
  mesh->topology.wireframe.attribute.buffer = NULL;

  vertex_index_copy(&mesh->topology.boundbox.index,
                    &mesh->topology.wireframe.index);
  mesh->topology.wireframe.index.buffer = NULL;

  mesh_topology_wireframe_upload(&mesh->topology.wireframe);

  JobGroup *wireframe_group = calloc(1, sizeof(JobGroup));
  job_group_init(wireframe_group, 2);

  // Create a worker for the wireframe creation (can be expensive for highpoly)
  WireframeJob *job = calloc(1, sizeof(*job));
  job->scene = scene;
  job->renderer = renderer;
  job->group = wireframe_group;
  job->mesh = mesh;
  job->src = mesh_topology_base_vertex(&mesh->topology.base);
  job->mesh_generation = 0; // TODO: remove it?

  job_system_submit(job_system, wireframe_group, wireframe_worker_start,
                    wireframe_worker_done, job);
}

/**
   Build meshes Boundbox shader in each scene list
   Establish pipeline from previously set bind groups
 */
void build_mesh_boundbox(Scene *scene, Mesh *mesh) {

#ifdef VERBOSE_BUILDING_PHASE
  logger_add(LoggerFlag_MeshBuild, "Boundbox %s", mesh->name);
#endif

  // create full boundbox topology
  MeshTopologyBoundbox *dest_topo = &mesh->topology.boundbox;
  mesh_topology_boundbox_create(&mesh->topology.base, mesh->model, dest_topo);
}
