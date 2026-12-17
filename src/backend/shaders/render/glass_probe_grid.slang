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
[[vk::binding(ENVIRONMENT_GRID_TEXTURE_BINDING,  ENVIRONMENT_GROUP)]] TextureCubeArray<float4>    probe_reflection_maps;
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

    // frost effect
    float3 perturbed_N = frost_normal(N, input.vUv, uGlass);
    float3 V = normalize(view.position.xyz - input.vFrag);

    // Fresnel + reflection direction (both from the frosted normal)
    float3 f = glass_fresnel(perturbed_N, V);
    float3 R = normalize(reflect(-V, perturbed_N));

    float4 skybox = skybox_map.Sample(linear_sampler, R);

    // TODO: probe reflection (proximity / weighted blending) is not wired yet.
    // alpha = 1 means "fully covered by the (black) probe", as in the original.
    float4 reflection = float4(0.0, 0.0, 0.0, 1.0);

    float4 composite = lerp(skybox, reflection, reflection.a);
    float4 combined  = glass_tint(uGlass, composite, f);
    return apply_fog(combined, uEnvironment.fog, length(input.vFrag - view.position.xyz));
}
