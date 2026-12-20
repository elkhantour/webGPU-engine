#ifndef _CAMERA_UNIFORM_H_
#define _CAMERA_UNIFORM_H_

#include <stdbool.h>

#include "camera.h"

ViewUniform *camera_uniform(Camera *);
void camera_uniform_update(Camera *);

#endif
