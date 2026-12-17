#ifndef _LIGHT_CORE_H_
#define _LIGHT_CORE_H_

#include <cglm/cglm.h>
#include <cglm/types.h>
#include <stdint.h>

#include "backend/registry.h"
#include "backend/ubo.h"
#include "utils/name.h"
#include "runtime/view/uniform.h"
#include "utils/projection.h"
#include "webgpu/webgpu.h"

enum {
  LIGHT_POINT_VIEWS = 6,
  LIGHT_SPOT_VIEW = 1,
  LIGHT_MAX_CAPACITY = 16,
};

typedef enum {
  LightType_Ambient,
  LightType_Point,
  LightType_Spot,
  LightType_Sun,
  LightType_COUNT,
} LightType;

// clang-format off
#define LIGHT_TYPES(_)\
  _(  PointLight,      point     )\
  _(  AmbientLight,    ambient   )\
  _(  SpotLight,       spot      )\
  _(  SunLight,        sun       )
// clang-format on

// light type
// NOTE: use __attribute__ on list AS WELL AS entries (pointlights...) else
// wrong alignment in list entries (i.e. _padding takes color.r value)
typedef struct {
  vec3 position;
  float cutoff;
  color color;
  mat4 views[LIGHT_POINT_VIEWS];
  float intensity;
  float inner_cutoff;
  float near;
  float far;
} __attribute__((aligned(16))) PointLightUniform;

typedef struct {
  color color;
  float intensity;
  float _pad[3];
} __attribute__((aligned(16))) AmbientLightUniform;

typedef struct {
  vec3 position;
  float cutoff;
  vec3 target;
  float inner_cutoff;
  color color;
  mat4 view;
  float intensity;
  float _pad[3];
} __attribute__((aligned(16))) SpotLightUniform;

typedef struct {
  vec3 position;
  float intensity;
  color color;
  mat4 view;
} __attribute__((aligned(16))) SunLightUniform;

typedef struct {
  union { // points to the LightListUniform entry
    AmbientLightUniform *ambient;
    PointLightUniform *point;
    SpotLightUniform *spot;
    SunLightUniform *sun;
  } uniform;
  size_t id;
  size_t offset;
} LightListSlot;

// core type
typedef struct {
  name_t name;
  reg_id_t id;
  vec3 position;
  color color;
  float intensity;
  float cutoff;
  float inner_cutoff;
  float near;
  float far;
  Projection views;
  UBOSlot ubo_projection[LIGHT_POINT_VIEWS]; // View entries (shadow)
  LightListSlot ubo_uniform;
} PointLight;

typedef struct {
  name_t name;
  reg_id_t id;
  vec3 position; // abstract, for UI purpose only
  color color;
  float intensity;
  LightListSlot ubo_uniform;
} AmbientLight;

typedef struct {
  name_t name;
  reg_id_t id;
  vec3 position;
  vec3 target;
  color color;
  float cutoff;
  float angle;
  float inner_cutoff;
  float intensity;
  Projection views;
  UBOSlot ubo_projection;
  LightListSlot ubo_uniform;
} SpotLight;

typedef struct {
  name_t name;
  reg_id_t id;
  vec3 position;
  color color;
  float size;
  float intensity;
  Projection views;
  UBOSlot ubo_projection;
  LightListSlot ubo_uniform;
} SunLight;

// descriptor type
typedef struct {
  const char *name;
  vec3 position;
  color color;
  float intensity;
  float cutoff;
  float inner_cutoff;
  float near;
  float far;
} PointLightDescriptor;

typedef struct {
  const char *name;
  vec3 position;
  color color;
  float intensity;
} AmbientLightDescriptor;

typedef struct {
  const char *name;
  vec3 position;
  vec3 target;
  color color;
  float cutoff;
  float angle;
  float inner_cutoff;
  float intensity;
} SpotLightDescriptor;

typedef struct {
  const char *name;
  vec3 position;
  color color;
  float size;
  float intensity;
} SunLightDescriptor;

typedef struct {
  WGPUTextureView texture;
  WGPUSampler sampler;
} LightTexture;

/* =============================== SHADOW PROCESS ==============================
  Shadows use a Shadow Map approach. Meaning that they render multiple
  time the scene but under various view angles (each lights angles) to generate
  Depth Maps.
   1.Point light use a Cube Shadow Map: meaning that we will use
   our point light as a cube rendering 6 times ou scene with different angles
   2. For Spot light use Cascade Shadow Map

   To Generate the Depth Map we only require a Vertex Shader (no Fragment) as to
  only traslate the vertices under the light projection point of view

  We will then store those Depth Maps in each lights as TextureView
  and Sampler
  Once our Depth Map are stored we can finally use them in our "base" shaders

  Process Diagram:

                +----------------------+
                |        Light         |
                +----------------------+
                          |
                   Light Projection
                    (cube/cascade)
                          |
                  *****************
                  * Render pass 1 *
                  *****************
                          |
                  Generate Depth Map
                          |
                    Store Depth Map
                       Texture
                          |
                +----------------------+
                |        Mesh          |
                +----------------------+
                          |
                  Bind Depth Texture
                          |
                    Compare with
                      Fragment
                          |
                  *****************
                  * Render pass 2 *
                  *****************

  ===========================================================================

 */

// constructors
#define _(Type, Label)                                                         \
  void Label##_light_create(Type *, Type##Descriptor *);                       \
  void Label##_light_destroy(Type *);                                          \
                                                                               \
  static inline const char *Label##_light_get_name(Type *light) {              \
    return light->name;                                                        \
  }                                                                            \
                                                                               \
  static inline void Label##_light_set_name(Type *light, const char *src) {    \
    name_copy(src, light->name);                                               \
  }

LIGHT_TYPES(_)
#undef _

// === Matrix Updates ===
/*
  Shadow views: each light view is a View entry (EngineUBO.view). The shadow
  pass only reads view_projection; position / near / far are there for
  shaders that need the light origin (point light linear depth).
*/
static inline void light_view_write(UBOSlot *slot, mat4 view_projection,
                                    const vec3 position, float near,
                                    float far) {
  ViewUniform *uniform = (ViewUniform *)slot->uniform;
  if (!uniform)
    return;

  glm_mat4_copy(view_projection, uniform->view_projection);
  glm_vec4((float *)position, 1.0f, uniform->position);
  uniform->near_clip = near;
  uniform->far_clip = far;
}

static inline void point_light_projection_update(PointLight *light) {
  projection_point(&light->views, light->position, light->near, light->far);

  for (uint8_t v = 0; v < light->views.count; v++)
    light_view_write(&light->ubo_projection[v], light->views.combined[v],
                     light->position, light->near, light->far);
}

static inline void spot_light_projection_update(SpotLight *light) {
  projection_spot(&light->views, light->position, light->target, light->angle);
  light_view_write(&light->ubo_projection, light->views.combined[0],
                   light->position, 0.0f, 0.0f);
}

static inline void sun_light_projection_update(SunLight *light) {
  projection_sun(&light->views, light->position, light->size);
  light_view_write(&light->ubo_projection, light->views.combined[0],
                   light->position, 0.0f, 0.0f);
}

#endif
