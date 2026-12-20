#include "probe.h"

#include <cglm/cam.h>
#include <cglm/vec3.h>
#include <stdint.h>

#include "backend/logger.h"
#include "backend/registry.h"
#include "backend/resource_manager.h"
#include "backend/ubo.h"
#include "reflection.h"
#include "grid.h"
#include "runtime/camera/camera.h"
#include "runtime/camera/uniform.h"
#include "utils/dyli.h"
#include "utils/projection.h"

/*

▗▄▄▖ ▗▄▄▖  ▗▄▖ ▗▄▄▖ ▗▄▄▄▖
▐▌ ▐▌▐▌ ▐▌▐▌ ▐▌▐▌ ▐▌▐▌
▐▛▀▘ ▐▛▀▚▖▐▌ ▐▌▐▛▀▚▖▐▛▀▀▘
▐▌   ▐▌ ▐▌▝▚▄▞▘▐▙▄▞▘▐▙▄▄▖

 */

void probe_reflection_create(ProbeReflection *probe, vec3 position) {

  probe->id = reg_register(probe, RegEntryType_ProbeReflection);
  glm_vec3_copy(position, probe->position);

  for (uint8_t i = 0; i < PROBE_REFLECTION_VIEW_COUNT; i++) {

    // shallow camera
    Camera *cam = &probe->camera[i];
    camera_create(cam, &(CameraCreateDescriptor){0});

    glm_vec3_copy((float *)probe->position, cam->position);
    glm_vec3_copy((float *)projection_cubemaps_directions[i], cam->forward);
    glm_vec3_copy((float *)projection_cubemaps_ups[i], cam->up);
  }
}

void probe_reflection_update_uniform(ProbeReflection *probe) {

  ProbeReflectionUniform *uniform =
      (ProbeReflectionUniform *)probe->ubo_uniform.uniform.reflection_probe;

  glm_vec3_copy(probe->position, uniform->position);
  uniform->radius = probe->radius;
}

/*
  One View entry per cube face (ubo_camera[i], allocated by the scene). The
  face camera writes view / position straight into it, the projection is the
  fixed 90 degree square frustum. Upload the entries after this.
*/
void probe_reflection_update_camera(ProbeReflection *probe) {

  for (uint8_t i = 0; i < PROBE_REFLECTION_VIEW_COUNT; i++) {
    Camera *cam = &probe->camera[i];
    ViewUniform *view = (ViewUniform *)probe->ubo_camera[i].uniform;

    camera_set_position(cam, probe->position);
    glm_vec3_add(cam->position, cam->forward, cam->target);
    glm_lookat(cam->position, cam->target, cam->up, cam->view);

    cam->uniform = view;
    if (!view)
      continue;

    const float res = (float)PROBE_REFLECTION_RESOLUTION;
    glm_perspective(GLM_PI_2f, 1.0f, PROBE_REFLECTION_NEAR,
                    PROBE_REFLECTION_FAR, view->projection);
    glm_vec4_copy((vec4){res, res, 1.0f / res, 1.0f / res}, view->size);
    view->near_clip = PROBE_REFLECTION_NEAR;
    view->far_clip = PROBE_REFLECTION_FAR;

    camera_uniform_update(cam); // view, position + view_projection
  }
}

/*

▗▄▄▖ ▗▄▄▖  ▗▄▖ ▗▄▄▖ ▗▄▄▄▖    ▗▖   ▗▄▄▄▖ ▗▄▄▖▗▄▄▄▖
▐▌ ▐▌▐▌ ▐▌▐▌ ▐▌▐▌ ▐▌▐▌       ▐▌     █  ▐▌     █
▐▛▀▘ ▐▛▀▚▖▐▌ ▐▌▐▛▀▚▖▐▛▀▀▘    ▐▌     █   ▝▀▚▖  █
▐▌   ▐▌ ▐▌▝▚▄▞▘▐▙▄▞▘▐▙▄▄▖    ▐▙▄▄▖▗▄█▄▖▗▄▄▞▘  █

 */

DynamicListStatus probe_reflection_list_create(ProbeReflectionList *list,
                                               const size_t capacity) {
  return DYLI_CREATE(list, capacity, sizeof(ProbeReflection *),
                     "Probe Reflection list");
}

DynamicListStatus probe_reflection_list_insert(ProbeReflectionList *list,
                                               ProbeReflection *entry) {

  // temporary (shader require static count for now)
  if (list->count == PROBE_REFLECTION_LIST_MAX_COUNT)
    return DynamicListStatus_UndefError;

  return DYLI_INSERT(list, (void *)&entry, 1);
}

ProbeReflection *probe_reflection_list_new_entry(ProbeReflectionList *list) {

  // temporary (shader require static count for now)
  if (list->count == PROBE_REFLECTION_LIST_MAX_COUNT)
    return NULL;

  ProbeReflection *probe = rem_new_probe_reflection();

  if (probe == NULL) {
    logger_add(LoggerFlag_Error,
               "Couldn't create new probe reflection. Max capacity reached.");
    return NULL;
  }

  DynamicListStatus insert = probe_reflection_list_insert(list, probe);

  if (insert != DynamicListStatus_Success) {
    logger_add(LoggerFlag_Error,
               "Couldn't insert new probe reflection. Error code: %d.", insert);
    return NULL;
  }

  return probe;
}

DynamicListStatus probe_reflection_list_remove(ProbeReflectionList *list,
                                               ProbeReflection *entry) {
  return DYLI_REMOVE(list, (void *)entry);
}

DynamicListStatus probe_reflection_list_destroy(ProbeReflectionList *list) {
  return DYLI_FREE(list);
}

void probe_reflection_destroy(ProbeReflection *probe) {
  // TODO
}
