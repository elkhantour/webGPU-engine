#ifndef _SCENE_DEBUG_VIEW_H_
#define _SCENE_DEBUG_VIEW_H_

#include <webgpu/webgpu.h>

#include "debug.h"

EXTERN_C_BEGIN

void scene_debug_view_create(SceneDebug *, const WGPUTextureView);

EXTERN_C_END

#endif
