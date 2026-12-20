#include "viewport.h"

#include <cglm/cam.h>
#include <cglm/mat4.h>
#include <cglm/util.h>
#include <math.h>
#include <stdlib.h>

#include "string.h"

void viewport_create(Viewport *viewport,
                     const ViewportCreateDescriptor *view_desc) {
  // set viewport default values
  viewport->fov = view_desc->fov;
  viewport->near_clip = view_desc->near_clip;
  viewport->far_clip = view_desc->far_clip;
  viewport->width = view_desc->width;
  viewport->height = view_desc->height;
  viewport->uniform = NULL;

  // init projection matrix
  viewport_update_projection(viewport);
}

void viewport_update_projection(Viewport *viewport) {

  // update projection matrix
  float fov = glm_rad(viewport->fov);
  float far = viewport->far_clip;
  float near = viewport->near_clip;
  float aspect = (float)viewport->width / (float)viewport->height;

  glm_perspective(fov, aspect, near, far, viewport->projection);
}

ViewUniform *viewport_uniform(Viewport *viewport) { return viewport->uniform; }

void viewport_uniform_update(Viewport *viewport) {

  viewport_update_projection(viewport);

  ViewUniform *uniform = viewport->uniform;
  if (!uniform)
    return;

  const float w = (float)viewport->width, h = (float)viewport->height;
  glm_vec4_copy((vec4){w, h, 1.0f / w, 1.0f / h}, uniform->size);
  uniform->near_clip = viewport->near_clip;
  uniform->far_clip = viewport->far_clip;
  glm_mat4_copy(viewport->projection, uniform->projection);

  view_uniform_finalize(uniform);
}

mat4 *viewport_projection(Viewport *vp) { return &vp->projection; }

void viewport_destroy(Viewport *vp) { memset(vp, 0, sizeof(Viewport)); }
