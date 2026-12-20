#ifndef _TEXTURE_READ_H_
#define _TEXTURE_READ_H_

#include <cglm/types.h>

#include "texture.h"

EXTERN_C_BEGIN

void texture_read_pixel(const Texture *, const ivec2, float *);

EXTERN_C_END
#endif
