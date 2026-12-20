#include "uniform.h"

#include <cglm/mat4.h>
#include <cglm/types.h>
#include <cglm/vec4.h>
#include <string.h>

#include "camera.h"

ViewUniform *camera_uniform(Camera *camera) { return camera->uniform; }

// writes the camera part of its view, then the combined view-projection
void camera_uniform_update(Camera *camera) {

  ViewUniform *uniform = camera->uniform;
  if (!uniform)
    return;

  glm_mat4_copy(camera->view, uniform->view);
  glm_vec4(camera->position, 1.0f, uniform->position);
  glm_vec4(camera->target, 1.0f, uniform->lookat);
  uniform->mode = camera->mode;

  view_uniform_finalize(uniform);
}
