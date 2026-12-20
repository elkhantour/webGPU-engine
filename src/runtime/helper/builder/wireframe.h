#ifndef _HELPER_BUILDER_WIREFRAME_H_
#define _HELPER_BUILDER_WIREFRAME_H_
#include <webgpu/webgpu.h>

#include "runtime/geometry/vertex/attribute.h"
#include "runtime/geometry/vertex/index.h"
#include "runtime/helper/helper.h"
#include "runtime/material/manager.h"
#include "runtime/mesh/mesh.h"
#include "utils/color.h"

#define HELPER_WIREFRAME_LINE_THICKNESS 0.001f

typedef struct {
  const char *name;
  VertexAttribute *vertex;
  VertexIndex *index;
  const Material *material;
} HelperCreateWireframeDescriptor;

void helper_create_wireframe(Mesh *, const HelperCreateWireframeDescriptor *);
void helper_wireframe_select_callback(HelperHighlightCallback *);
void helper_wireframe_deselect_callback(HelperHighlightCallback *);

#endif
