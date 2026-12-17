#ifndef _PIPELINE_LAYOUT_BILLBOARD_H_
#define _PIPELINE_LAYOUT_BILLBOARD_H_

#include "runtime/camera/camera.h"
#include "runtime/material/uniform.h"
#include "runtime/mesh/mesh.h"
#include "runtime/pipeline/pipeline.h"
#include "runtime/viewport/viewport.h"
#include "utils/path.h"

#include "commons.h"
#include <webgpu/webgpu.h>

static const WGPUBindGroupLayoutDescriptor billboard_material_bind_group = {
    // Group 2
    .label = "Billboard Group 2 (Material Data)",
    .entryCount = 3,
    .entries =
        (WGPUBindGroupLayoutEntry[3]){
            {
                .binding = 0, // billboard_texture
                .visibility = WGPUShaderStage_Fragment,
                .texture =
                    (WGPUTextureBindingLayout){
                        .sampleType = WGPUTextureSampleType_Float,
                        .viewDimension = WGPUTextureViewDimension_2D,
                        .multisampled = false,
                    },
            },
            {
                .binding = 1, // texture_sampler
                .visibility = WGPUShaderStage_Fragment,
                .sampler =
                    (WGPUSamplerBindingLayout){
                        .type = WGPUSamplerBindingType_Filtering,
                    },
            },
            {
                .binding = 2, // uBillboard
                .visibility = WGPUShaderStage_Fragment | WGPUShaderStage_Vertex,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_Uniform,
                        .hasDynamicOffset = false,
                        .minBindingSize = sizeof(BillboardMaterialUniform),
                    },
            },
        },
};

static const RenderPipelineStateObject layout_billboard = {
    .label = "Pipeline Bind Groups - Billboard",
    .shader_path = PATH_SHADER("billboard/billboard.wgsl"),
    .bind_groups_count = 3,
    .bind_groups = {&mvp_layout, &instance_layout, &billboard_material_bind_group},
    .bindings = {.mvp = &mvp_binding},
    .pipeline_attributes = {
        .blend_state = &blend_alpha,
    }};

#endif
