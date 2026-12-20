#ifndef _HELPER_POINT_LIGHT_H_
#define _HELPER_POINT_LIGHT_H_

#include "runtime/helper/helper.h"
#include "runtime/light/light.h"
#include "runtime/light/list.h"
#include "runtime/mesh/mesh.h"

EXTERN_C_BEGIN

/* base */
void helper_point_light_create(Helper *, PointLight *,
                               const HelperCreateDescriptor *);

void helper_point_light_shadow_create(Helper *, PointLight *,
                                      const HelperCreateDescriptor *);

// accessor
void helper_point_light_get_position(Helper *, vec3);
void helper_point_light_get_rotation(Helper *, vec3);
void helper_point_light_get_scale(Helper *, vec3);

EXTERN_C_END

#endif
