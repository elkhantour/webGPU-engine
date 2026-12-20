#ifndef _DEBUG_VIEWS_H_
#define _DEBUG_VIEWS_H_
#include <cglm/cglm.h>
#include <cglm/types.h>
#include <stddef.h>
#include <webgpu/webgpu.h>

#include "runtime/mesh/mesh.h"
#include "runtime/mesh/mesh.h"
/**
   Debug View allows to display on screen an array of textures (i.e.renders)
 */

enum {
  VIEW_MAX_CAPACITY = 12,
  VIEW_MARGIN = 10,
};

typedef struct {
  vec2 size;
  vec2 position;
  WGPUTextureView texture_view;
} ViewDescriptor;

typedef struct {

} DebugViewCreateDescriptor;

typedef STATIC_LIST(Mesh, VIEW_MAX_CAPACITY) DebugView;

void debug_view_create(DebugView *, const DebugViewCreateDescriptor *);
void debug_view_add(DebugView *, const ViewDescriptor *);
size_t debug_view_count(DebugView *);

#endif
