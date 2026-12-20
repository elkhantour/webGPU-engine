#ifndef _CAMERA_RAYCAST_METHOD_H_
#define _CAMERA_RAYCAST_METHOD_H_

#include "runtime/raycast/raycast.h"
#include "runtime/viewport/viewport.h"
#include "raycast.h"
#include "./callback.h"
#include "./hit_list.h"
#include "runtime/raycast/raycast.h"
#include "runtime/viewport/viewport.h"
#include "runtime/raycast/raycast.h"
#include "runtime/viewport/viewport.h"

typedef void (*camera_raycast_cast_method)(Raycast *, Camera *, Viewport *);

void camera_raycast_cast_method_mouse(Raycast *, Camera *, Viewport *);
void camera_raycast_cast_method_center(Raycast *, Camera *, Viewport *);
#endif
