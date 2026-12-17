#include "samplers.h"

#include <stddef.h>

#include "backend/context.h"
#include "backend/logger.h"
#include "backend/resource_manager.h"

WGPUSampler g_std_sampler[STD_SAMPLER_COUNT] = {0};

#define SAMPLER_REPEAT                                                         \
  .addressModeU = WGPUAddressMode_Repeat,                                      \
  .addressModeV = WGPUAddressMode_Repeat,                                      \
  .addressModeW = WGPUAddressMode_Repeat

#define SAMPLER_CLAMP                                                          \
  .addressModeU = WGPUAddressMode_ClampToEdge,                                 \
  .addressModeV = WGPUAddressMode_ClampToEdge,                                 \
  .addressModeW = WGPUAddressMode_ClampToEdge

#define SAMPLER_LINEAR                                                         \
  .magFilter = WGPUFilterMode_Linear, .minFilter = WGPUFilterMode_Linear,      \
  .mipmapFilter = WGPUMipmapFilterMode_Linear

#define SAMPLER_NEAREST                                                        \
  .magFilter = WGPUFilterMode_Nearest, .minFilter = WGPUFilterMode_Nearest,    \
  .mipmapFilter = WGPUMipmapFilterMode_Nearest

/**
   ▗▄▄▖  ▗▄▖ ▗▖  ▗▖▗▄▄▖ ▗▖   ▗▄▄▄▖▗▄▄▖  ▗▄▄▖
  ▐▌   ▐▌ ▐▌▐▛▚▞▜▌▐▌ ▐▌▐▌   ▐▌   ▐▌ ▐▌▐▌
   ▝▀▚▖▐▛▀▜▌▐▌  ▐▌▐▛▀▘ ▐▌   ▐▛▀▀▘▐▛▀▚▖ ▝▀▚▖
  ▗▄▄▞▘▐▌ ▐▌▐▌  ▐▌▐▌   ▐▙▄▄▖▐▙▄▄▖▐▌ ▐▌▗▄▄▞▘

   Unlike std textures there is nothing to upload: each sampler is fully
   described by its descriptor, so the table below is the whole set.
 */

static const WGPUSamplerDescriptor sampler_descriptor[STD_SAMPLER_COUNT] = {
    [SamplerType_Linear] =
        {
            .label = "Standard Sampler Linear",
            SAMPLER_REPEAT,
            SAMPLER_LINEAR,
            .lodMinClamp = 0.0f,
            .lodMaxClamp = 32.0f,
            .maxAnisotropy = 1,
        },

    [SamplerType_LinearClamp] =
        {
            .label = "Standard Sampler Linear Clamp",
            SAMPLER_CLAMP,
            SAMPLER_LINEAR,
            .lodMinClamp = 0.0f,
            .lodMaxClamp = 32.0f,
            .maxAnisotropy = 1,
        },

    [SamplerType_Nearest] =
        {
            .label = "Standard Sampler Nearest",
            SAMPLER_REPEAT,
            SAMPLER_NEAREST,
            .lodMinClamp = 0.0f,
            .lodMaxClamp = 32.0f,
            .maxAnisotropy = 1,
        },

    [SamplerType_NearestClamp] =
        {
            .label = "Standard Sampler Nearest Clamp",
            SAMPLER_CLAMP,
            SAMPLER_NEAREST,
            .lodMinClamp = 0.0f,
            .lodMaxClamp = 32.0f,
            .maxAnisotropy = 1,
        },

    // comparison sampler: textureSampleCompare in the shader, layout entry
    // type WGPUSamplerBindingType_Comparison. Linear = 2x2 hardware PCF.
    [SamplerType_Depth] =
        {
            .label = "Standard Sampler Depth",
            SAMPLER_CLAMP,
            .magFilter = WGPUFilterMode_Linear,
            .minFilter = WGPUFilterMode_Linear,
            .mipmapFilter = WGPUMipmapFilterMode_Nearest,
            .lodMinClamp = 0.0f,
            .lodMaxClamp = 32.0f,
            .compare = WGPUCompareFunction_LessEqual,
            .maxAnisotropy = 1,
        },
};

void standard_samplers_init() {

  logger_add(LoggerFlag_Process, "Caching standard samplers...");

  for (size_t i = 0; i < STD_SAMPLER_COUNT; i++)
    g_std_sampler[i] = rem_new_sampler(&sampler_descriptor[i]);
}

void standard_samplers_destroy() {
  for (size_t i = 0; i < STD_SAMPLER_COUNT; i++)
    rem_destroy_sampler(&g_std_sampler[i]);
}

WGPUSampler std_sampler(const SamplerType type) { return g_std_sampler[type]; }

/**
   True if the sampler is one of the standard ones: never release those from a
   bind group / shader update, other resources still use them.
 */
bool is_std_sampler(const WGPUSampler sampler) {

  for (size_t i = 0; i < STD_SAMPLER_COUNT; i++)
    if (sampler == std_sampler(i))
      return true;

  return false;
}
