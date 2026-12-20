#ifndef _DEBUG_RAY_H_
#define _DEBUG_RAY_H_

#include <cglm/types.h>

#include "runtime/debug/debug.h"
#include "runtime/mesh/mesh.h"
#include "utils/color.h"

EXTERN_C_BEGIN

/*
  Debug rays: one line mesh holding any number of segments.
    Mesh *line;
    debug_ray_create(debug, &line);
    debug_ray_add_point(line, origin, target, color); // repeat
    debug_ray_build(debug, line);                      // upload + track
*/
void debug_ray_create(DebugManager *, Mesh **);
void debug_ray_add_point(Mesh *, vec3 origin, vec3 target, color);
void debug_ray_build(DebugManager *, Mesh *);

EXTERN_C_END

#endif
