#ifndef _VIEW_UNIFORM_H_
#define _VIEW_UNIFORM_H_

#include <cglm/cglm.h>
#include <stdint.h>

/*
  One entry per rendered view (main camera + viewport, light, probe face).
  Matches `View` in core/types.slang. Picked by dynamic offset: 256 bytes.
  view_projection is first so code that wrote a lone view-projection matrix
  at offset 0 (lights) still lands in the right field.
*/
typedef struct {
  mat4 view_projection;
  mat4 view;
  mat4 projection;
  vec4 position;
  vec4 lookat;
  vec4 size; // width, height, 1 / width, 1 / height
  float near_clip;
  float far_clip;
  uint32_t mode;
  uint32_t _pad;
} ViewUniform;

_Static_assert(sizeof(ViewUniform) == 256, "ViewUniform must be 256 bytes");

static inline void view_uniform_finalize(ViewUniform *u) {
  glm_mat4_mul(u->projection, u->view, u->view_projection);
}

#endif
