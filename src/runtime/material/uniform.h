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
_Static_assert(sizeof(PbrMaterialUniform) == 64, "PbrMaterialUniform");

// render/line.slang: WireframeMaterial
typedef struct {
  vec4 color;
  float thickness;
  float _pad[3];
} WireframeMaterialUniform;
_Static_assert(sizeof(WireframeMaterialUniform) == 32,
               "WireframeMaterialUniform");

// materials/glass.slang: Glass
typedef struct {
  float roughness;
  float frost_scale;
  float frost_strength;
  float _pad;
  vec4 color;
} GlassMaterialUniform;
_Static_assert(sizeof(GlassMaterialUniform) == 32, "GlassMaterialUniform");

// render/grid.slang: GridData (same layout as the editor GridUniform + pad)
typedef struct {
  vec4 color;
  float size;
  float cell_size;
  float thickness;
  float _pad;
} GridMaterialUniform;
_Static_assert(sizeof(GridMaterialUniform) == 32, "GridMaterialUniform");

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
_Static_assert(sizeof(BillboardMaterialUniform) == 16,
               "BillboardMaterialUniform");


// <shader>.slang: FixedScaleMaterial (uColor + uFixedScale grouped)
typedef struct {
  vec4 color;
  float fixed_scale;
  float _pad[3];
} UnlitMaterialUniform;
_Static_assert(sizeof(UnlitMaterialUniform) == 32, "UnlitMaterialUniform");

typedef struct {
  float blur;
  float _pad[3];
} SkyboxMaterialUniform;
_Static_assert(sizeof(SkyboxMaterialUniform) == 16, "SkyboxMaterialUniform");

#endif
