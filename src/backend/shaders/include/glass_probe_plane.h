#ifndef _PIPELINE_LAYOUT_GLASS_PROBE_PLANE_H_
#define _PIPELINE_LAYOUT_GLASS_PROBE_PLANE_H_

#include "runtime/camera/camera.h"
#include "runtime/mesh/mesh.h"
#include "runtime/pipeline/pipeline.h"
#include "runtime/pipeline/render.h"
#include "runtime/probe/reflection/core.h"
#include "runtime/probe/reflection/plane.h"
#include "runtime/scene/environment/core.h"
#include "runtime/viewport/viewport.h"
#include "utils/path.h"

#include "commons.h"
#include "runtime/material/uniform.h"
#include "pbr.h"

#include <webgpu/webgpu.h>


/* Group 2: glass material. Environment, probes and skybox moved to the
 * shared environment group (3, pbr_lighting_bind_group). */
static const WGPUBindGroupLayoutDescriptor glass_material_bind_group = {
    .label = "Group 2 (Glass Material)",
    .entryCount = 1,
    .entries =
        (WGPUBindGroupLayoutEntry[]){
            {
                .binding = 0, // uGlass
                .visibility = WGPUShaderStage_Fragment,
                .buffer =
                    (WGPUBufferBindingLayout){
                        .type = WGPUBufferBindingType_Uniform,
                        .hasDynamicOffset = false,
                        .minBindingSize = sizeof(GlassMaterialUniform),
                    },
            },
        },
};

static const RenderPipelineStateObject layout_glass_probe_plane = {
    .label = "Pipeline Bind Groups - Glass Probe Plane",
    .shader_path = PATH_SHADER("glass_probe_plane/glass_probe_plane.wgsl"),
    .bind_groups_count = 4,
    .bind_groups = {&mvp_layout, &instance_layout, &glass_material_bind_group,
                    &pbr_lighting_bind_group},
    .bindings =
        {
            .mvp = &mvp_binding,
            .probe = &pbr_probe,
            .environment = &pbr_env,
        },
};

#endif
