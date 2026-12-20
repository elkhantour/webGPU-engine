#ifndef _TEXTURE_WRITE_H_
#define _TEXTURE_WRITE_H_

#include <stdint.h>
#include <cglm/types.h>
#include <stddef.h>

#include "texture.h"
#include "utils/dyli.h"

typedef enum {
  TextureWriteMethod_Replace,
  TextureWriteMethod_Add,
  TextureWriteMethod_Mul,
  TextureWriteMethod_Sub,
  TextureWriteMethod_Div,
} TextureWriteMethod;

typedef uint8_t *gradient_color;

typedef struct {
  gradient_color color;
  float position;
} TextureGradientStop;

typedef DYNAMIC_LIST(TextureGradientStop) TextureGradient;

typedef struct {
  const Texture *source;
  texture_data *destination;
  float thickness;
  float diffusion;
  TextureWriteMethod write_method;

  struct {
    float x, y;
    float *value;
  } start;

  struct {
    float x, y;
    float *value;
  } end;

} TextureWriteLineDescriptor;

typedef struct {
  struct {
    ivec2 position;
    float *value;
  } a;

  struct {
    ivec2 position;
    float *value;
  } b;

  struct {
    ivec2 position;
    float *value;
  } c;

} TextureTriangleGradientDescriptor;

typedef struct {
  const Texture *source;
  texture_data *destination;
  TextureTriangleGradientDescriptor *points;
  size_t count;
  TextureWriteMethod write_method;
} TextureWriteTriangleGradientDescriptor;

EXTERN_C_BEGIN

void texture_write(unsigned char, texture_data, TextureWriteMethod);

void texture_write_gradient(Texture *, const TextureGradient *,
                            TextureWriteMethod);

void texture_write_fill(Texture *, const uint8_t *);

void texture_write_alpha(Texture *, uint8_t);

void texture_write_triangle_gradient(
    const TextureWriteTriangleGradientDescriptor *);
void texture_write_line(const TextureWriteLineDescriptor *);
void texture_write_pixel(Texture *, int, vec2, TextureWriteMethod);

EXTERN_C_END

#endif
