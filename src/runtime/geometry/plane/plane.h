#ifndef _PLANE_H_
#define _PLANE_H_

#include <cglm/cglm.h>
#include <cglm/types.h>

typedef struct {
  vec3 normal;
  float d;
} InfinitePlane;

void inf_plane_create(InfinitePlane *, vec3, vec3);

#endif
