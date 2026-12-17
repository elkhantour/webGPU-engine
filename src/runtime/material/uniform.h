#ifndef _MATERIAL_UNIFORM_H_
#define _MATERIAL_UNIFORM_H_

#include <cglm/cglm.h>
#include <stdint.h>

/*
  Material parameters, one struct per material type. Each mirrors the Slang
  struct its shader reads (ConstantBuffer at the material group).
*/

// lighting/material.slang: PBRMaterial
typedef struct {
  vec4 base_color_factor;
  vec3 emissive_factor;
  float metallic_factor;
  float roughness_factor;
  float specular_factor;
  float normal_scale;
  float occlusion_strength;
  float alpha_threshold;
  float _pad[3];
} PbrMaterialUniform;

// render/line.slang: WireframeMaterial
typedef struct {
  vec4 color;
  float thickness;
  float _pad[3];
} WireframeMaterialUniform;

// materials/glass.slang: Glass
typedef struct {
  float roughness;
  float frost_scale;
  float frost_strength;
  float _pad;
  vec4 color;
} GlassMaterialUniform;

// render/grid.slang: GridData (same layout as the editor GridUniform + pad)
typedef struct {
  vec4 color;
  float size;
  float cell_size;
  float thickness;
  float _pad;
} GridMaterialUniform;

// render/billboard.slang: BillboardMaterial
typedef enum {
  BillboardSizeMode_Screen = 0, // constant pixel size
  BillboardSizeMode_World = 1,  // scaled by the mesh like any object
} BillboardSizeMode;

typedef struct {
  uint32_t size_mode; // BillboardSizeMode
  float pixel_size;   // BillboardSizeMode_Screen only
  float _pad[2];
} BillboardMaterialUniform;

_Static_assert(sizeof(PbrMaterialUniform) == 64, "PbrMaterialUniform");
_Static_assert(sizeof(WireframeMaterialUniform) == 32, "WireframeMaterialUniform");
_Static_assert(sizeof(GlassMaterialUniform) == 32, "GlassMaterialUniform");
_Static_assert(sizeof(GridMaterialUniform) == 32, "GridMaterialUniform");
_Static_assert(sizeof(BillboardMaterialUniform) == 16, "BillboardMaterialUniform");

/* The pool pads each slot to 256 bytes (uniform offset alignment): each
   material binds its own slot at ubo_offset(). */

#endif
