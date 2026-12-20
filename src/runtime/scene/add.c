#include "add.h"

#include "backend/logger.h"
#include "layer.h"
#include "runtime/camera/camera.h"
#include "runtime/camera/list.h"
#include "runtime/light/light.h"
#include "runtime/light/list.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/ref_list.h"
#include "runtime/probe/reflection/grid.h"
#include "runtime/probe/reflection/plane.h"
#include "runtime/probe/reflection/reflection.h"
#include "scene.h"

/**
    ▗▖   ▗▄▄▄▖ ▗▄▄▖▗▖ ▗▖▗▄▄▄▖▗▄▄▖
    ▐▌     █  ▐▌   ▐▌ ▐▌  █ ▐▌
    ▐▌     █  ▐▌▝▜▌▐▛▀▜▌  █  ▝▀▚▖
    ▐▙▄▄▖▗▄█▄▖▝▚▄▞▘▐▌ ▐▌  █ ▗▄▄▞▘

 */
PointLight *scene_add_point_light(Scene *scene, PointLightDescriptor *desc) {

  PointLight *light = light_list_new_point_light(&scene->lights.point);
  if (light == NULL) {
    logger_add(LoggerFlag_Error, "Scene point light capacity reached maximum.");
    return NULL;
  }

  point_light_create(light, desc);
  return light;
}

SpotLight *scene_add_spot_light(Scene *scene, SpotLightDescriptor *desc) {

  SpotLight *light = light_list_new_spot_light(&scene->lights.spot);
  if (light == NULL) {
    logger_add(LoggerFlag_Error, "Scene spot light capacity reached maximum.");
    return NULL;
  }

  spot_light_create(light, desc);
  return light;
}

SunLight *scene_add_sun_light(Scene *scene, SunLightDescriptor *desc) {

  SunLight *light = light_list_new_sun_light(&scene->lights.sun);
  if (light == NULL) {
    logger_add(LoggerFlag_Error, "Scene sun light capacity reached maximum.");
    return NULL;
  }

  sun_light_create(light, desc);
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
