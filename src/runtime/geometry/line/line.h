#ifndef _LINE_H_
#define _LINE_H_

#include <cglm/cglm.h>
#include <cglm/types.h>
#include <stddef.h>
#include <stdint.h>
#include <webgpu/webgpu.h>

#include "runtime/geometry/vertex/attribute.h"
#include "runtime/geometry/vertex/index.h"
#include "runtime/geometry/vertex/vertex.h"
#include "runtime/material/manager.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/mesh.h"

#define LINE_THICKNESS_BASE 0.0015f
#define LINE_THICKNESS_STRONG 0.0030f

enum {
  LINE_MAX_POINTS = 1024,
  LINE_VERTEX_COUNT = 4, // generate 8 (2*4) vertex per line
  LINE_INDEX_COUNT = 6,  // generate 12 (2*6) index per line
};

typedef struct {
  const char *name;
  const Material *material;
} LineCreateDescriptor;

typedef struct {
  VertexAttribute *vertex;
  VertexIndex *index;
  vec3 points;
  color color;
} LineCreatePlaneDescriptor;

typedef struct {
  vindex_t index;
} LineAnchor;

void line_create(Mesh *, const LineCreateDescriptor *);
void line_add_point(vec3, vec3, vec3, VertexAttribute *, VertexIndex *);
void line_update_buffer(Mesh *);
void line_set_vertex(const vec3, const vec3, const vec3, const vec2,
                     const size_t, float *);

#endif
