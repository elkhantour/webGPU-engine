#ifndef _COMPUTE_PIPELINE_LAYOUT_FRUSTUM_H_
#define _COMPUTE_PIPELINE_LAYOUT_FRUSTUM_H_

#include "utils/path.h"
#include "backend/compute/frustum.h"
#include "backend/instances.h"
#include "runtime/mesh/ubo.h"
#include "backend/pipeline/compute.h"
#include <webgpu/webgpu.h>

static const WGPUBindGroupLayoutDescriptor frustum_bind_group = {
    .label = "Group 0 - frustum",
    .entryCount = 6,
    .entries =
        (WGPUBindGroupLayoutEntry[]){
            {
                .binding = 0, // params (planes + instance_count)
                .visibility = WGPUShaderStage_Compute,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_Uniform,
                        .hasDynamicOffset = false,
                        .minBindingSize = sizeof(FrustumUniform),
                    },
            },
            {
                .binding = 1, // meshes (engine mesh pool, world bounds)
                .visibility = WGPUShaderStage_Compute,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_ReadOnlyStorage,
                        .hasDynamicOffset = false,
                        .minBindingSize = sizeof(MeshUniform),
                    },
            },
            {
                .binding = 2, // instances (bucket InstanceRef)
                .visibility = WGPUShaderStage_Compute,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_ReadOnlyStorage,
                        .hasDynamicOffset = false,
                        .minBindingSize = sizeof(InstanceRef),
                    },
            },
            {
                .binding = 3, // visible indices
                .visibility = WGPUShaderStage_Compute,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_Storage,
                        .hasDynamicOffset = false,
                        .minBindingSize = sizeof(uint32_t),
                    },
            },
            {
                .binding = 4, // draw args (atomic instanceCount)
                .visibility = WGPUShaderStage_Compute,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_Storage,
                        .hasDynamicOffset = false,
                        .minBindingSize = sizeof(uint32_t),
                    },
            },
            {
                .binding = 5, // batch offsets
                .visibility = WGPUShaderStage_Compute,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_ReadOnlyStorage,
                        .hasDynamicOffset = false,
                        .minBindingSize = sizeof(uint32_t),
                    },
            },
        },
};

static const ComputePipelineStateObject layout_frustum = {
    .label = "Compute Pipeline Bind Groups - frustum layout",
    .shader_path = PATH_SHADER("frustum/frustum.wgsl"),
    .bind_groups_count = 1,
    .bind_groups = {&frustum_bind_group},
};

#endif
