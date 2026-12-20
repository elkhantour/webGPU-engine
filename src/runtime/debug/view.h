#ifndef _DEBUG_VIEW_H_
#define _DEBUG_VIEW_H_

#include <webgpu/webgpu.h>

#include "runtime/debug/debug.h"
#include "runtime/viewport/viewport.h"

enum {
  VIEW_MARGIN = 10, // gap between previews, in % of the view
};

EXTERN_C_BEGIN

// preview a texture view on a small plane, laid out in a grid with the others.
// The viewport only gives the aspect ratio of the plane.
void debug_view_create(DebugManager *, const WGPUTextureView, const Viewport *);

EXTERN_C_END

#endif
