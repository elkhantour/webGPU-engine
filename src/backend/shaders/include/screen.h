#ifndef _PIPELINE_LAYOUT_SCREEN_H_
#define _PIPELINE_LAYOUT_SCREEN_H_

#include "runtime/camera/camera.h"
#include "runtime/mesh/mesh.h"
#include "runtime/pipeline/pipeline.h"
#include "runtime/viewport/viewport.h"
#include "utils/path.h"
#include "commons.h"
#include <cglm/cglm.h>
#include <webgpu/webgpu.h>


// Group 0: empty (no scene), Group 1: instances (commons.h)

static const WGPUBindGroupLayoutDescriptor screen_layout_texture = {
    // Group 2: Texture + Sampler
    .label = "Group 2 - Screen Texture",
    .entryCount = 3,
    .entries =
        (WGPUBindGroupLayoutEntry[]){
            {
                // texture
                .binding = 0,
                .visibility = WGPUShaderStage_Fragment,
                .texture =
                    (WGPUTextureBindingLayout){
                        .sampleType = WGPUTextureSampleType_Float,
                        .viewDimension = WGPUTextureViewDimension_2D,
                        .multisampled = false,
                    },
            },
            {
                // texture_sampler
                .binding = 1,
                .visibility = WGPUShaderStage_Fragment,
                .sampler =
                    (WGPUSamplerBindingLayout){
                        .type = WGPUSamplerBindingType_Filtering,
                    },
            },
            {
                // texture_coordinates
                .binding = 2,
                .visibility = WGPUShaderStage_Fragment,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_Uniform,
                        .minBindingSize = sizeof(TextureCoordinatesUniform),
			.hasDynamicOffset = false,
                    },
            },
        },
};

static const WGPUDepthStencilState screen_depth_stencil = {
    .format = TEXTURE_FORMAT_DEPTH, // FOR UI (DEFAULT IS
                                    // TEXTURE_FORMAT_DEPTH_STENCIL), MAYBE NEED
                                    // TO CREATE ANOTHER PIPELINE "SCREEN_UI"
    .depthWriteEnabled = false,
    .depthCompare = WGPUCompareFunction_Undefined,
};

static const RenderPipelineStateObject layout_screen = {
    .label = "Pipeline Bind Groups - Screen",
    .shader_path = PATH_SHADER("screen/screen.wgsl"),
    .bind_groups_count = 3,
    // no scene: group 0 stays as an empty placeholder (bind an empty group)
    .bind_groups = {&empty_layout, &instance_layout, &screen_layout_texture},
    .pipeline_attributes = {.stencil_state = &screen_depth_stencil},
};

#endif
