#ifndef _HELPER_BUILDER_BILLBOARD_H_
#define _HELPER_BUILDER_BILLBOARD_H_

#include "runtime/helper/helper.h"
#define HELPER_BILLBOARD_SCALE ((vec3){0.85f, 0.85f, 0.85f})

#include <cglm/cglm.h>
#include <cglm/types.h>
#include <stddef.h>
#include <webgpu/webgpu.h>

#include "runtime/mesh/mesh.h"
#include "runtime/mesh/mesh.h"

typedef struct {
  vec3 *position;
  vec3 *scale;

  const char *label;
  const struct Material *material; // Material_Billboard
  const vec2 uv0, uv1;
} HelperCreateBillboardDescriptor;

void helper_create_billboard(Mesh *, const HelperCreateBillboardDescriptor *);

void helper_billboard_select_callback(HelperHighlightCallback *);
void helper_billboard_deselect_callback(HelperHighlightCallback *);
#endif
