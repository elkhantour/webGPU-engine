#include "include/bind_layouts.h"
import core.types;
import core.fog;
import bindings.scene;
import lighting.probes;
import materials.glass;

// ---- material (group 2) ----------------------------------------------------
[[vk::binding(0, MATERIAL_GROUP)]] ConstantBuffer<Glass> uGlass;

// ---- environment (group 3, same layout as pbr) -----------------------------
[[vk::binding(ENVIRONMENT_UNIFORM_BINDING,       ENVIRONMENT_GROUP)]] ConstantBuffer<Environment> uEnvironment;
[[vk::binding(ENVIRONMENT_PROBES_BINDING,        ENVIRONMENT_GROUP)]] ConstantBuffer<ProbeList>   uProbes;
[[vk::binding(ENVIRONMENT_PLANE_TEXTURE_BINDING, ENVIRONMENT_GROUP)]] Texture2DArray<float4>      probe_reflection_maps;
[[vk::binding(ENVIRONMENT_SKYBOX_BINDING,        ENVIRONMENT_GROUP)]] TextureCube<float4>         skybox_map;
[[vk::binding(ENVIRONMENT_SAMPLER_BINDING,       ENVIRONMENT_GROUP)]] SamplerState                linear_sampler;

[shader("vertex")]
GlassVertexOut vs_main(VertexIn input, uint instance_id : SV_InstanceID)
{
    return glass_vertex(input, instance_object(instance_id), uView);
}

[shader("fragment")]
float4 fs_main(GlassVertexOut input) : SV_Target
{
    View view = uView;
    float3 N = normalize(input.vNorm);

    // frost effect (used for the reflection tint only, Fresnel uses the clean normal)
    float3 V = normalize(view.position.xyz - input.vFrag);
    float3 f = glass_fresnel(N, V);

    float3 view_dir = normalize(input.vFrag - view.position.xyz);
    float3 R = reflect(view_dir, N);

    float4 skybox = skybox_map.Sample(linear_sampler, R);

    // TODO: planar reflection (disabled). The plane assigned to this instance
    //   is instance_info(slot).plane_index (pass the slot from the vertex stage):
    //   uv = compute_reflection_uv(uView.projection, uProbes.reflection_plane[i].view, vFrag)
    //   reflection = probe_reflection_maps.SampleLevel(linear_sampler,
    //                    float3(uv, texture_layer), 2.0);  reflection.a /= 1.3;
    float4 reflection = float4(0.0);

    float4 composite = lerp(skybox, reflection, reflection.a);
    float4 combined  = glass_tint(uGlass, composite, f);
    return apply_fog(combined, uEnvironment.fog, length(input.vFrag - view.position.xyz));
}
