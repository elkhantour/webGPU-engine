#include "add.h"

#include <stdint.h>
#include <stdio.h>

#include "backend/logger.h"
#include "backend/registry.h"
#include "backend/shaders/shaders.h"
#include "backend/ubo.h"
#include "scene.h"
#include "layer.h"
#include "runtime/camera/camera.h"
#include "runtime/camera/list.h"
#include "runtime/light/light.h"
#include "runtime/light/list.h"
#include "runtime/light/uniform.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/list.h"
#include "runtime/mesh/ref_list.h"
#include "runtime/mesh/uniform.h"
#include "runtime/probe/reflection/reflection.h"
#include "runtime/probe/reflection/grid.h"
#include "runtime/probe/reflection/plane.h"
#include "runtime/probe/reflection/probe.h"
#include "runtime/probe/uniform.h"
#include "runtime/scene/stat.h"
#include "utils/projection.h"

/* light/probe count changed: refresh the list uniform and upload it */
static inline void scene_upload_light_list(Scene *scene) {
  light_list_uniform_update(&scene->lights);
  ubo_upload_entry(scene->ubo->environment, EnvironmentUBO_LightList,
                   &scene->lights.ubo_slot);
}

static inline void scene_upload_probe_list(Scene *scene) {
  probe_list_update_uniform(&scene->probes);
  ubo_upload_entry(scene->ubo->environment, EnvironmentUBO_ProbeList,
                   &scene->probes.ubo_slot);
}

/**
    ▗▖   ▗▄▄▄▖ ▗▄▄▖▗▖ ▗▖▗▄▄▄▖▗▄▄▖
    ▐▌     █  ▐▌   ▐▌ ▐▌  █ ▐▌
    ▐▌     █  ▐▌▝▜▌▐▛▀▜▌  █  ▝▀▚▖
    ▐▙▄▄▖▗▄█▄▖▝▚▄▞▘▐▌ ▐▌  █ ▗▄▄▞▘

 */
PointLight *scene_add_point_light(Scene *scene, PointLightDescriptor *desc,
                                  const LightCreateFlag flag) {

  PointLight *light = light_list_new_point_light(&scene->lights.point);
  if (light == NULL) {
    logger_add(LoggerFlag_Error, "Scene point light capacity reached maximum.");
    return NULL;
  }

  point_light_create(light, desc);

  light->ubo_uniform = light_list_uniform_new_entry(
      scene->lights.ubo_slot.uniform, LightType_Point);
  point_light_uniform_update(light);

  if (flag & LightCreateFlag_Shadow) {

    for (uint8_t i = 0; i < PROJECTION_VIEW_COUNT; i++)
      light->ubo_projection[i] = ubo_new_entry(scene->ubo->view, ViewUBO_View);

    point_light_projection_update(light);

    for (uint8_t i = 0; i < PROJECTION_VIEW_COUNT; i++)
      ubo_upload_entry(scene->ubo->view, ViewUBO_View,
                       &light->ubo_projection[i]);
  }

  scene_upload_light_list(scene);
  return light;
}

SpotLight *scene_add_spot_light(Scene *scene, SpotLightDescriptor *desc,
                                const LightCreateFlag flag) {

  SpotLight *light = light_list_new_spot_light(&scene->lights.spot);
  if (light == NULL) {
    logger_add(LoggerFlag_Error, "Scene spot light capacity reached maximum.");
    return NULL;
  }

  spot_light_create(light, desc);

  light->ubo_uniform = light_list_uniform_new_entry(
      scene->lights.ubo_slot.uniform, LightType_Spot);
  spot_light_uniform_update(light);

  if (flag & LightCreateFlag_Shadow) {
    light->ubo_projection = ubo_new_entry(scene->ubo->view, ViewUBO_View);
    spot_light_projection_update(light);
    ubo_upload_entry(scene->ubo->view, ViewUBO_View, &light->ubo_projection);
  }

  scene_upload_light_list(scene);
  return light;
}

SunLight *scene_add_sun_light(Scene *scene, SunLightDescriptor *desc,
                              const LightCreateFlag flag) {

  SunLight *light = light_list_new_sun_light(&scene->lights.sun);
  if (light == NULL) {
    logger_add(LoggerFlag_Error, "Scene sun light capacity reached maximum.");
    return NULL;
  }

  sun_light_create(light, desc);

  light->ubo_uniform = light_list_uniform_new_entry(
      scene->lights.ubo_slot.uniform, LightType_Sun);
  sun_light_uniform_update(light);

  if (flag & LightCreateFlag_Shadow) {
    light->ubo_projection = ubo_new_entry(scene->ubo->view, ViewUBO_View);
    sun_light_projection_update(light);
    ubo_upload_entry(scene->ubo->view, ViewUBO_View, &light->ubo_projection);
  }

  scene_upload_light_list(scene);
  return light;
}

AmbientLight *scene_add_ambient_light(Scene *scene,
                                      AmbientLightDescriptor *desc) {

  AmbientLight *light = light_list_new_ambient_light(&scene->lights.ambient);
  if (light == NULL) {
    logger_add(LoggerFlag_Error,
               "Scene ambient light capacity reached maximum.");
    return NULL;
  }

  ambient_light_create(light, desc);

  light->ubo_uniform = light_list_uniform_new_entry(
      scene->lights.ubo_slot.uniform, LightType_Ambient);
  ambient_light_uniform_update(light);

  scene_upload_light_list(scene);
  return light;
}

/**
    ▗▄▄▖ ▗▄▄▖  ▗▄▖ ▗▄▄▖ ▗▄▄▄▖ ▗▄▄▖
    ▐▌ ▐▌▐▌ ▐▌▐▌ ▐▌▐▌ ▐▌▐▌   ▐▌
    ▐▛▀▘ ▐▛▀▚▖▐▌ ▐▌▐▛▀▚▖▐▛▀▀▘ ▝▀▚▖
    ▐▌   ▐▌ ▐▌▝▚▄▞▘▐▙▄▞▘▐▙▄▄▖▗▄▄▞▘

 */
ProbeReflectionGrid *
scene_add_probe_reflection_grid(Scene *scene,
                                ProbeReflectionGridDescriptor *desc) {

  ProbeReflectionGrid *grid =
      probe_reflection_grid_list_new_entry(&scene->probes.reflection_probe);
  if (grid == NULL) {
    logger_add(LoggerFlag_Error,
               "Scene reflection grid capacity reached maximum.");
    return NULL;
  }

  probe_reflection_grid_create(grid, desc);

  // add each probe of the grid to the probe list ubo
  for (uint16_t i = 0; i < grid->probes.count; i++) {
    ProbeReflection *probe = grid->probes.entries[i];

    probe->ubo_uniform = probe_list_uniform_new_entry(
        scene->probes.ubo_slot.uniform, ProbeType_ReflectionProbe);
    probe_reflection_update_uniform(probe);

    // one view per cube face
    for (uint8_t v = 0; v < PROBE_REFLECTION_VIEW_COUNT; v++)
      probe->ubo_camera[v] = ubo_new_entry(scene->ubo->view, ViewUBO_View);

    probe_reflection_update_camera(probe);

    for (uint8_t v = 0; v < PROBE_REFLECTION_VIEW_COUNT; v++)
      ubo_upload_entry(scene->ubo->view, ViewUBO_View, &probe->ubo_camera[v]);
  }

  scene_upload_probe_list(scene);
  return grid;
}

ProbeReflectionPlane *
scene_add_probe_reflection_plane(Scene *scene,
                                 ProbeReflectionPlaneDescriptor *desc) {

  ProbeReflectionPlane *probe =
      probe_reflection_plane_list_new_entry(&scene->probes.reflection_plane);
  if (probe == NULL) {
    logger_add(LoggerFlag_Error,
               "Scene reflection plane capacity reached maximum.");
    return NULL;
  }

  probe_reflection_plane_create(probe, desc);

  probe->ubo_uniform = probe_list_uniform_new_entry(
      scene->probes.ubo_slot.uniform, ProbeType_ReflectionPlane);
  probe_reflection_plane_update_uniform(probe);

  probe->ubo_camera = ubo_new_entry(scene->ubo->view, ViewUBO_View);
  probe_reflection_plane_update_camera(probe);
  ubo_upload_entry(scene->ubo->view, ViewUBO_View, &probe->ubo_camera);

  scene_upload_probe_list(scene);
  return probe;
}

/**
     ▗▄▄▖ ▗▄▖ ▗▖  ▗▖▗▄▄▄▖▗▄▄▖  ▗▄▖
    ▐▌   ▐▌ ▐▌▐▛▚▞▜▌▐▌   ▐▌ ▐▌▐▌ ▐▌
    ▐▌   ▐▛▀▜▌▐▌  ▐▌▐▛▀▀▘▐▛▀▚▖▐▛▀▜▌
    ▝▚▄▄▖▐▌ ▐▌▐▌  ▐▌▐▙▄▄▖▐▌ ▐▌▐▌ ▐▌

 */
Camera *scene_add_camera(Scene *scene, const CameraCreateDescriptor *desc) {

  Camera *camera = camera_list_new_camera(&scene->cameras);
  if (camera == NULL) {
    logger_add(LoggerFlag_Error, "Scene camera capacity reached maximum.");
    return NULL;
  }

  camera_create(camera, desc);
  return camera;
}

/**
  ▗▖  ▗▖▗▄▄▄▖ ▗▄▄▖▗▖ ▗▖
  ▐▛▚▞▜▌▐▌   ▐▌   ▐▌ ▐▌
  ▐▌  ▐▌▐▛▀▀▘ ▝▀▚▖▐▛▀▜▌
  ▐▌  ▐▌▐▙▄▄▖▗▄▄▞▘▐▌ ▐▌

 */

SceneStatus scene_add_mesh(Scene *scene, Mesh *mesh, const char *layer) {

  // per-mesh GPU data now lives in the render bucket instances
  mesh_ref_list_insert(&scene->meshes, mesh);

  return SceneStatus_Success;
}

/**
   Add a list of mesh pointers (presumably from the scene mesh pool) to a
   pipeline. Meaning each meshes are going to be build depending on the pipeline
   and the current render mode.
 */
void scene_add_mesh_ref_list(Scene *scene, MeshRefList *list,
                             const char *layer) {
  for (size_t i = 0; i < list->count; i++)
    scene_add_mesh(scene, list->entries[i], layer);
}
