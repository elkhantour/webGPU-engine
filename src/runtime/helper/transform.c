#include "transform.h"

#include <stdint.h>

#include "backend/shadow_map/shadow_map.h"
#include "backend/shadow_map/draw.h"
#include "runtime/engine/ubo.h"
#include "runtime/geometry/aabb/aabb.h"
#include "runtime/light/list.h"
#include "runtime/light/uniform.h"
#include "runtime/mesh/transform.h"
#include "runtime/mesh/uniform.h"
#include "runtime/probe/probe.h"
#include "runtime/probe/uniform.h"

/*
  Whole helper: run the item callback of the gizmo mode on every item.
  (Replaces the per-type helper_list_system_* functions, which all did this.)
*/
void helper_apply_transform(const HelperTransform *desc, GizmoMode mode) {

  Helper *helper = desc->helper;

  for (size_t i = 0; i < helper->items.count; i++) {
    HelperItem *item = &helper->items.entries[i];
    if (item->transform_callback[mode] == NULL)
      continue;

    item->transform_callback[mode](&(const HelperItemTransform){
        .item = item,
        .ubo = desc->ubo,
        .renderer = desc->renderer,
        .light_list = desc->light_list,
        .probe_list = desc->probe_list,
        .value = desc->value,
    });
  }
}

/*

    ▗▖   ▗▄▄▄▖ ▗▄▄▖▗▖ ▗▖▗▄▄▄▖▗▄▄▖
    ▐▌     █  ▐▌   ▐▌ ▐▌  █ ▐▌
    ▐▌     █  ▐▌▝▜▌▐▛▀▜▌  █  ▝▀▚▖
    ▐▙▄▄▖▗▄█▄▖▝▚▄▞▘▐▌ ▐▌  █ ▗▄▄▞▘


 */

/* upload queues (CPU entries are already written by the caller) */
static inline void queue_light_list(const HelperItemTransform *desc) {
  ubo_update_queue_insert(desc->ubo->environment, EnvironmentUBO_LightList,
                          desc->light_list->ubo_slot.id);
}

static inline void queue_probe_list(const HelperItemTransform *desc) {
  ubo_update_queue_insert(desc->ubo->environment, EnvironmentUBO_ProbeList,
                          desc->probe_list->ubo_slot.id);
}

static inline void queue_view(const HelperItemTransform *desc,
                              const UBOSlot *slot) {
  ubo_update_queue_insert(desc->ubo->view, ViewUBO_View, slot->id);
}

// Base transform

#define _(Type, Label)                                                         \
  void helper_transform_##Label##_set_position(                                \
      const HelperItemTransform *desc) {                                       \
                                                                               \
    Type *light = (Type *)desc->item->target;                                  \
                                                                               \
    glm_vec3_copy((float *)desc->value, light->position);                      \
                                                                               \
    Label##_uniform_update(light);                                             \
    queue_light_list(desc);                                                    \
                                                                               \
    /* the icon mesh queues its own mesh pool entry */                         \
    mesh_set_position(desc->item->mesh, desc->value);                          \
  }                                                                            \
                                                                               \
  void helper_transform_##Label##_set_rotation(                                \
      const HelperItemTransform *desc) {}                                      \
  void helper_transform_##Label##_set_scale(const HelperItemTransform *desc) {}

HELPER_LIGHT_ITEMS(_)
#undef _

// Shadow transform
static inline void
helper_transform_point_light_update_shadow(const HelperItemTransform *);
static inline void
helper_transform_spot_light_update_shadow(const HelperItemTransform *);
static inline void
helper_transform_sun_light_update_shadow(const HelperItemTransform *);

void helper_transform_point_light_update_shadow(
    const HelperItemTransform *desc) {

  PointLight *light = (PointLight *)desc->item->target;
  Renderer *renderer = desc->renderer;

  if (renderer_draw_mode(desc->renderer) == RendererDrawMode_Texture) {

    // light views (CPU) -> View entries, then queue them
    point_light_projection_update(light);

    for (uint8_t i = 0; i < PROJECTION_VIEW_COUNT; i++)
      queue_view(desc, &light->ubo_projection[i]);

    ShadowMap *sm = &renderer->shadow_map;
    const size_t caster_index = shadow_map_point_light_index(sm, light);

    shadow_map_draw_point_light(&renderer->shadow_map, caster_index, NULL);
  }
}

void helper_transform_spot_light_update_shadow(
    const HelperItemTransform *desc) {

  SpotLight *light = (SpotLight *)desc->item->target;
  Renderer *renderer = desc->renderer;

  if (renderer_draw_mode(desc->renderer) == RendererDrawMode_Texture) {

    spot_light_projection_update(light);
    queue_view(desc, &light->ubo_projection);

    ShadowMap *sm = &renderer->shadow_map;
    const size_t caster_index = shadow_map_spot_light_index(sm, light);

    shadow_map_draw_spot_light(&renderer->shadow_map, caster_index, NULL);
  }
}

void helper_transform_sun_light_update_shadow(const HelperItemTransform *desc) {

  SunLight *light = (SunLight *)desc->item->target;
  Renderer *renderer = desc->renderer;

  if (renderer_draw_mode(desc->renderer) == RendererDrawMode_Texture) {

    sun_light_projection_update(light);
    queue_view(desc, &light->ubo_projection);

    ShadowMap *sm = &renderer->shadow_map;
    const size_t caster_index = shadow_map_sun_light_index(sm, light);

    shadow_map_draw_sun_light(&renderer->shadow_map, caster_index, NULL);
  }
}

// TODO make macro
void helper_transform_point_light_shadow_set_position(
    const HelperItemTransform *desc) {

  PointLight *light = (PointLight *)desc->item->target;

  glm_vec3_copy((float *)desc->value, light->position);

  point_light_uniform_update(light);
  queue_light_list(desc);

  mesh_set_position(desc->item->mesh, desc->value);
  mesh_ubo_update(desc->item->mesh, desc->ubo->mesh, MeshUBO_Mesh);
  helper_transform_point_light_update_shadow(desc);
}

void helper_transform_spot_light_shadow_set_position(
    const HelperItemTransform *desc) {

  SpotLight *light = (SpotLight *)desc->item->target;

  glm_vec3_copy((float *)desc->value, light->position);

  spot_light_uniform_update(light);
  queue_light_list(desc);

  mesh_set_position(desc->item->mesh, desc->value);
  mesh_ubo_update(desc->item->mesh, desc->ubo->mesh, MeshUBO_Mesh);
  helper_transform_spot_light_update_shadow(desc);
}

void helper_transform_sun_light_shadow_set_position(
    const HelperItemTransform *desc) {

  SunLight *light = (SunLight *)desc->item->target;

  glm_vec3_copy((float *)desc->value, light->position);

  sun_light_uniform_update(light);
  queue_light_list(desc);

  mesh_set_position(desc->item->mesh, desc->value);
  mesh_ubo_update(desc->item->mesh, desc->ubo->mesh, MeshUBO_Mesh);
  helper_transform_sun_light_update_shadow(desc);
}

void helper_transform_point_light_shadow_set_rotation(
    const HelperItemTransform *desc) {}
void helper_transform_point_light_shadow_set_scale(
    const HelperItemTransform *desc) {}

void helper_transform_sun_light_shadow_set_rotation(
    const HelperItemTransform *desc) {}
void helper_transform_sun_light_shadow_set_scale(
    const HelperItemTransform *desc) {}

void helper_transform_spot_light_shadow_set_rotation(
    const HelperItemTransform *desc) {}
void helper_transform_spot_light_shadow_set_scale(
    const HelperItemTransform *desc) {}

/*

    ▗▄▄▖ ▗▄▖ ▗▖  ▗▖▗▄▄▄▖▗▄▄▖  ▗▄▖
   ▐▌   ▐▌ ▐▌▐▛▚▞▜▌▐▌   ▐▌ ▐▌▐▌ ▐▌
   ▐▌   ▐▛▀▜▌▐▌  ▐▌▐▛▀▀▘▐▛▀▚▖▐▛▀▜▌
   ▝▚▄▄▖▐▌ ▐▌▐▌  ▐▌▐▙▄▄▖▐▌ ▐▌▐▌ ▐▌


*/

void helper_transform_camera_set_position(const HelperItemTransform *desc) {

  // transform target
  camera_set_position(desc->item->target, desc->value);

  // transform mesh
  mesh_set_position(desc->item->mesh, desc->value);
  mesh_ubo_update(desc->item->mesh, desc->ubo->mesh, MeshUBO_Mesh);
}

void helper_transform_camera_set_rotation(const HelperItemTransform *desc) {}
void helper_transform_camera_set_scale(const HelperItemTransform *desc) {}

/**

                          ▗▄▄▖▗▄▄▖ ▗▄▄▄▖▗▄▄▄
                         ▐▌   ▐▌ ▐▌  █  ▐▌  █
                         ▐▌▝▜▌▐▛▀▚▖  █  ▐▌  █
                         ▝▚▄▞▘▐▌ ▐▌▗▄█▄▖▐▙▄▄▀

             ▗▄▄▖ ▗▄▄▄▖▗▄▄▄▖▗▖   ▗▄▄▄▖ ▗▄▄▖▗▄▄▄▖▗▄▄▄▖ ▗▄▖ ▗▖  ▗▖
             ▐▌ ▐▌▐▌   ▐▌   ▐▌   ▐▌   ▐▌     █    █  ▐▌ ▐▌▐▛▚▖▐▌
             ▐▛▀▚▖▐▛▀▀▘▐▛▀▀▘▐▌   ▐▛▀▀▘▐▌     █    █  ▐▌ ▐▌▐▌ ▝▜▌
             ▐▌ ▐▌▐▙▄▄▖▐▌   ▐▙▄▄▖▐▙▄▄▖▝▚▄▄▖  █  ▗▄█▄▖▝▚▄▞▘▐▌  ▐▌



 */

/**
   Update the position list according to the origin on top the casual mesh
   translation.
 */
void helper_transform_probe_reflection_grid_bound_set_position(
    const HelperItemTransform *desc) {

  mesh_set_position(desc->item->mesh, desc->value);
  mesh_ubo_update(desc->item->mesh, desc->ubo->mesh, MeshUBO_Mesh);
}

void helper_transform_probe_reflection_grid_bound_set_scale(
    const HelperItemTransform *desc) {
  // mesh_set_scale(desc->mesh->mesh, desc->offset);
}

void helper_transform_probe_reflection_grid_set_position(
    const HelperItemTransform *desc) {

  mesh_set_position(desc->item->mesh, desc->value);
  mesh_ubo_update(desc->item->mesh, desc->ubo->mesh, MeshUBO_Mesh);

  ProbeReflection *probe = (ProbeReflection *)desc->item->target;
  glm_vec3_copy(desc->item->mesh->position, probe->position);

  // probe list entry
  probe_reflection_update_uniform(probe);
  queue_probe_list(desc);

  // 6 face views
  probe_reflection_update_camera(probe);
  for (uint8_t i = 0; i < PROBE_REFLECTION_VIEW_COUNT; i++)
    queue_view(desc, &probe->ubo_camera[i]);
}

void helper_transform_probe_reflection_grid_set_rotation(
    const HelperItemTransform *desc) {}

void helper_transform_probe_reflection_grid_set_scale(
    const HelperItemTransform *desc) {
  // print_vec3(desc->offset);
}

/**

                       ▗▄▄▖ ▗▖    ▗▄▖ ▗▖  ▗▖▗▄▄▄▖
                       ▐▌ ▐▌▐▌   ▐▌ ▐▌▐▛▚▖▐▌▐▌
                       ▐▛▀▘ ▐▌   ▐▛▀▜▌▐▌ ▝▜▌▐▛▀▀▘
                       ▐▌   ▐▙▄▄▖▐▌ ▐▌▐▌  ▐▌▐▙▄▄▖

            ▗▄▄▖ ▗▄▄▄▖▗▄▄▄▖▗▖   ▗▄▄▄▖ ▗▄▄▖▗▄▄▄▖▗▄▄▄▖ ▗▄▖ ▗▖  ▗▖
            ▐▌ ▐▌▐▌   ▐▌   ▐▌   ▐▌   ▐▌     █    █  ▐▌ ▐▌▐▛▚▖▐▌
            ▐▛▀▚▖▐▛▀▀▘▐▛▀▀▘▐▌   ▐▛▀▀▘▐▌     █    █  ▐▌ ▐▌▐▌ ▝▜▌
            ▐▌ ▐▌▐▙▄▄▖▐▌   ▐▙▄▄▖▐▙▄▄▖▝▚▄▄▖  █  ▗▄█▄▖▝▚▄▞▘▐▌  ▐▌


   The below function detects which scene meshes are within the probe
   radius/bound-box and update each meshes uniform so register or clear the
   probes index and count so the mesh shader can reference the right probe index
   for the reflection computing.

   By default the meshes reflection only reflecte the skybox. However if a mesh
   is within a probe reflection bound/radius, it takes the probe ID as to render
   the respective reflection texture in the shader.

   Note that only one reflection plane or grid can be active per mesh.

   NOTE:
   Currently this function in unused as automatically assigning reflected meshes
   cause various issue in deciding if a mesh should be self-reflected or not, it
   uselessly complexify the overall process.

   As a solution to this we directly assign/ bind each mesh a probe directly to
   have more efficient and optimized control on the probe reflection handle and
   self reflection.
 */
void helper_transform_probe_reflection_plane_update_mesh_uniform(
    const HelperItemTransform *desc) {

  MeshRefList reflection_meshes = {0};
  // FIXME
  // scene_query_with_flags(desc->scene,
  //                               RendererMeshFlag_Reflection,
  //                                 &reflection_meshes);

  ProbeReflectionPlane *probe = (ProbeReflectionPlane *)desc->item->target;
  probe_reflection_plane_update_boundbox(probe);

  for (uint8_t i = 0; i < reflection_meshes.count; i++) {

    Mesh *mesh = reflection_meshes.entries[i];

    const bool intersect =
        aabb_intersect(&probe->boundbox, &mesh->topology.boundbox.world);

    // the setters write the mesh pool entry themselves
    if (intersect) {
      mesh_set_probe_reflection_plane(mesh, desc->ubo->mesh, MeshUBO_Mesh,
                                      (uint32_t)probe->ubo_uniform.id);
      // FIXME mesh_route_system_hide_mesh(desc->, desc->renderer,
      // pipeline_mesh);
    } else {
      mesh_clear_probe_reflection_plane(mesh, desc->ubo->mesh, MeshUBO_Mesh);
      // FIXME render_pass_enable_mesh(&probes->reflection_plane.pass,
      // pipeline_mesh);
    }
  }
}

void helper_transform_probe_reflection_plane_set_position(
    const HelperItemTransform *desc) {

  mesh_set_position(desc->item->mesh, desc->value);
  mesh_ubo_update(desc->item->mesh, desc->ubo->mesh, MeshUBO_Mesh);

  ProbeReflectionPlane *probe = (ProbeReflectionPlane *)desc->item->target;
  glm_vec3_copy(desc->item->mesh->position, probe->position);
  probe->signed_distance = glm_dot(probe->normal, probe->position);
  probe_reflection_plane_update_boundbox(probe);

  // mirrored view first: the plane uniform copies its view matrix
  probe_reflection_plane_update_camera(probe);
  queue_view(desc, &probe->ubo_camera);

  probe_reflection_plane_update_uniform(probe);
  queue_probe_list(desc);
}

void helper_transform_probe_reflection_plane_set_rotation(
    const HelperItemTransform *desc) {}

void helper_transform_probe_reflection_plane_set_scale(
    const HelperItemTransform *desc) {
  // print_vec3(desc->offset);
}
