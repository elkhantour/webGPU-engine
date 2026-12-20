#ifndef _HELPER_SUN_LIGHT_H_
#define _HELPER_SUN_LIGHT_H_

#include "runtime/helper/helper.h"
#include "runtime/light/light.h"
#include "runtime/light/list.h"
#include "runtime/mesh/mesh.h"

EXTERN_C_BEGIN

/* Base */
void helper_sun_light_create(Helper *, SunLight *,
                             const HelperCreateDescriptor *);

void helper_sun_light_shadow_create(Helper *, SunLight *,
                                    const HelperCreateDescriptor *);

void helper_sun_light_get_position(Helper *, vec3);
void helper_sun_light_get_rotation(Helper *, vec3);
void helper_sun_light_get_scale(Helper *, vec3);
EXTERN_C_END

#endif
