#ifndef _SCENE_DEBUG_RAY_H_
#define _SCENE_DEBUG_RAY_H_

#include <cglm/types.h>

#include "debug.h"
#include "utils/color.h"
#include "runtime/mesh/mesh.h"

void scene_debug_ray_create(SceneDebug *, Mesh **);
void scene_debug_ray_add_point(Mesh *, vec3, vec3, color);
void scene_debug_ray_build(SceneDebug *, Mesh *);

#endif
