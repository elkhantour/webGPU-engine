#ifndef _HELPER_AMBIENT_LIGHT_H_
#define _HELPER_AMBIENT_LIGHT_H_

#include "runtime/helper/helper.h"
#include "runtime/light/light.h"
#include "runtime/mesh/mesh.h"

EXTERN_C_BEGIN

void helper_ambient_light_create(Helper *, AmbientLight *,
                                 const HelperCreateDescriptor *);

// accessor
void helper_ambient_light_get_position(Helper *, vec3);
void helper_ambient_light_get_rotation(Helper *, vec3);
void helper_ambient_light_get_scale(Helper *, vec3);

EXTERN_C_END

#endif
