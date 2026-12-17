#ifndef _STD_PIPELINE_MODULES_COMMONS_H_
#define _STD_PIPELINE_MODULES_COMMONS_H_

#include "runtime/mesh/mesh.h"
#include "runtime/pipeline/pipeline.h"
#include "runtime/view/uniform.h"
#include "utils/projection.h"

#include "webgpu/webgpu.h"
#include <stddef.h>
#include <stdint.h>

#include "bind_layouts.h"

/* ---------------------------------------------------------------------------
 * Render pass bind groups (see bind_layouts.h)
 *   0 scene | 1 instance | 2 material | 3 environment
 * ------------------------------------------------------------------------- */

// Element sizes of the instance group buffers. Must match `MeshData` and
// `InstanceRef` in core/types.slang.
#define INSTANCE_MESH_SIZE 112u // MeshUniform (runtime/mesh/ubo.h)
#define INSTANCE_REF_SIZE 16u   // InstanceRef (backend/instances.h)

/* Group 1: instances. No dynamic offsets: the batch is selected by the draw's
 * firstInstance (instance_index = firstInstance + i). */
static const WGPUBindGroupLayoutDescriptor instance_layout = {
    .label = "Group 1 (Instances)",
    .entryCount = 3,
    .entries =
        (WGPUBindGroupLayoutEntry[]){
            {
                // meshes: array<MeshData>, the engine mesh pool
                .binding = INSTANCE_MESHES_BINDING,
                .visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_ReadOnlyStorage,
                        .hasDynamicOffset = false,
                        .minBindingSize = INSTANCE_MESH_SIZE,
                    },
            },
            {
                // visible: array<u32>, indices into instances, per batch
                .binding = INSTANCE_VISIBLE_BINDING,
                .visibility = WGPUShaderStage_Vertex,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_ReadOnlyStorage,
                        .hasDynamicOffset = false,
                        .minBindingSize = sizeof(uint32_t),
                    },
            },
            {
                // instances: array<InstanceRef>, mesh / batch / material
                .binding = INSTANCE_INSTANCES_BINDING,
                .visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_ReadOnlyStorage,
                        .hasDynamicOffset = false,
                        .minBindingSize = INSTANCE_REF_SIZE,
                    },
            },
        },
};

/* Placeholder for a group a pipeline doesn't use but must keep in place.
 * Only `screen` needs it now (no scene at group 0). Bind an empty bind group
 * created from this layout. Pipelines without a material no longer need it:
 * they just stop at group 1. */
static const WGPUBindGroupLayoutDescriptor empty_layout = {
    .label = "Empty Group",
    .entryCount = 0,
    .entries = NULL,
};

static const WGPUBindGroupLayoutEntry mvp_layout_entry[1] = {
    {
        .binding = SCENE_VIEW_BINDING,
        .visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment,
        .buffer =
            (WGPUBufferBindingLayout){
                .type = WGPUBufferBindingType_Uniform,
                .hasDynamicOffset = true,
                .minBindingSize = sizeof(ViewUniform),
            },
    },
};

/* Group 0: scene. One View, dynamic offset = which view (camera, light,
 * probe face). Same layout in every pass, shadow included. */
static const WGPUBindGroupLayoutDescriptor mvp_layout = {
    .label = "Group 0 (View)",
    .entryCount = 1,
    .entries = mvp_layout_entry,
};

static const PipelineBindingMVP mvp_binding = {
    .group = SCENE_GROUP,
    .projection = PIPELINE_BINDING_UNDEFINED, // part of the View
    .view = SCENE_VIEW_BINDING,
    .model = PIPELINE_BINDING_UNDEFINED, // per-object data is in group 1
};

static const WGPUBlendState blend_alpha = {
    .color =
        {
            .srcFactor = WGPUBlendFactor_SrcAlpha,
            .dstFactor = WGPUBlendFactor_OneMinusSrcAlpha,
            .operation = WGPUBlendOperation_Add,
        },
    .alpha =
        {
            .srcFactor = WGPUBlendFactor_One,
            .dstFactor = WGPUBlendFactor_OneMinusSrcAlpha,
            .operation = WGPUBlendOperation_Add,
        },
};


static const WGPUPrimitiveState primitive_double_sided = {
    .frontFace = WGPUFrontFace_CCW,
    .cullMode = WGPUCullMode_None,
    .topology = WGPUPrimitiveTopology_TriangleList,
    .stripIndexFormat = WGPUIndexFormat_Undefined,
};


#endif
