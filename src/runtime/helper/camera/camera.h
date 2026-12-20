#ifndef _HELPER_CAMERA_H_
#define _HELPER_CAMERA_H_

#include "runtime/camera/camera.h"

#include <cglm/types.h>

#include "runtime/camera/camera.h"
#include "runtime/helper/helper.h"
#include "runtime/mesh/mesh.h"

EXTERN_C_BEGIN

void helper_camera_create(Helper *, Camera *, const HelperCreateDescriptor *);

void helper_camera_lookat(Helper *, vec3, vec3);
void helper_camera_fov(Helper *, float);

EXTERN_C_END

#endif
