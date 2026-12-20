#ifndef _PIPELINE_LAYOUT_SHADOW_H_
#define _PIPELINE_LAYOUT_SHADOW_H_

#include "runtime/camera/camera.h"
#include "runtime/mesh/mesh.h"
#include "backend/pipeline/render.h"
#include "runtime/viewport/viewport.h"
#include "utils/path.h"
#include "commons.h"
#include "backend/shadow_map/shadow_map.h"

#include <webgpu/webgpu.h>

// group 0: the light's View (mvp_layout), group 1: instances
static const PipelineBindingMVP shadow_mvp = {
    .group = SCENE_GROUP,
    .projection = PIPELINE_BINDING_UNDEFINED,
    .view = SCENE_VIEW_BINDING,
    .model = PIPELINE_BINDING_UNDEFINED,
};

static const WGPUMultisampleState shadow_multisample = {
    .alphaToCoverageEnabled = false,
    .mask = 0xFFFFFFFF,
    .count = PipelineMultisampleCount_1x,
};

static const WGPUDepthStencilState shadow_stencil = {
    .format = SHADOW_DEPTH_FORMAT,
    .depthWriteEnabled = true,
    .depthCompare = WGPUCompareFunction_Less,
};


static const RenderPipelineStateObject layout_shadow = {
    .label = "Pipeline Bind Groups - Shadow",
    .shader_path = PATH_SHADER("shadow/shadow.wgsl"),
    .bind_groups_count = 2,
    .bind_groups = {&mvp_layout, &instance_layout},
    .pipeline_attributes =
        {
            .multisample_state = &shadow_multisample,
            .stencil_state = &shadow_stencil,
            .primitive_state = &primitive_double_sided,
        },
};

#endif
