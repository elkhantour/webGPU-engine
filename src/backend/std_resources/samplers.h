#ifndef _STD_SAMPLER_CORE_H_
#define _STD_SAMPLER_CORE_H_
#include <stdbool.h>
#include <webgpu/webgpu.h>

/*
  Shared samplers, created once. A sampler is only a descriptor (no data), so
  every bind group needing the same filtering can use the same one.
*/

typedef enum {
  SamplerType_Linear,      // repeat, trilinear: materials, textures
  SamplerType_LinearClamp, // clamp, trilinear: screen, post fx, probes
  SamplerType_Nearest,     // repeat, no filtering: pixel art, lookups
  SamplerType_NearestClamp, // clamp, no filtering: data textures, g-buffer
  SamplerType_Depth,        // comparison (PCF) for shadow maps
  SamplerType_COUNT,
} SamplerType;

enum {
  STD_SAMPLER_COUNT = SamplerType_COUNT,
};

extern WGPUSampler g_std_sampler[STD_SAMPLER_COUNT];

void standard_samplers_init();
void standard_samplers_destroy();
bool is_std_sampler(const WGPUSampler);
WGPUSampler std_sampler(const SamplerType);

#endif
