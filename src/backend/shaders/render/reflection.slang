#include "include/bind_layouts.h"
import core.types;
import core.fog;
import bindings.scene;
import lighting.lights;
import lighting.material;
import lighting.forward;
import materials.pbr_surface;

// Lightweight PBR used when rendering reflection probes:
// direct lights + ambient + fog. No shadows, no IBL, no alpha discard.
// Same bind groups as pbr.slang.

// ---- material (group 2) ----------------------------------------------------
[[vk::binding(0, MATERIAL_GROUP)]] Texture2D<float4> diffuse_texture;
[[vk::binding(1, MATERIAL_GROUP)]] Texture2D<float4> metallic_texture;
[[vk::binding(2, MATERIAL_GROUP)]] Texture2D<float4> normal_texture;
[[vk::binding(3, MATERIAL_GROUP)]] Texture2D<float4> emissive_texture;
[[vk::binding(4, MATERIAL_GROUP)]] Texture2D<float4> occlusion_texture;
[[vk::binding(5, MATERIAL_GROUP)]] SamplerState      linear_sampler;
[[vk::binding(6, MATERIAL_GROUP)]] ConstantBuffer<PBRMaterial> uPBR;

// ---- environment (group 3) -------------------------------------------------
[[vk::binding(0, ENVIRONMENT_GROUP)]] ConstantBuffer<Environment> uEnvironment;
[[vk::binding(1, ENVIRONMENT_GROUP)]] ConstantBuffer<LightList>   uLights;

[shader("vertex")]
PbrVertexOut vs_main(VertexIn input, uint instance_id : SV_InstanceID)
{
    return pbr_vertex(input, instance_object(instance_id), uView);
}

[shader("fragment")]
float4 fs_main(PbrVertexOut input) : SV_Target
{
    float3 cam_pos = uView.position.xyz;
    float2 uv = input.vUv;

    float4 albedo    = diffuse_texture.Sample(linear_sampler, uv);
    float4 metallic  = metallic_texture.Sample(linear_sampler, uv);
    float4 normal    = normal_texture.Sample(linear_sampler, uv);
    float4 occlusion = occlusion_texture.Sample(linear_sampler, uv);
    float4 emissive  = emissive_texture.Sample(linear_sampler, uv);

    Material material = create_material(albedo, metallic, normal, occlusion, emissive, uPBR);
    float3 world_normal = normalize(tbn_transform(input.vTangent, input.vBitangent,
                                                  input.vNormal, material.normal));

    DirectLighting direct = accumulate_lights(material, uLights, input.vFrag, world_normal, cam_pos);

    float4 combined = float4(direct.ambient + direct.Lo + material.emissive, 1.0);
    return apply_fog(combined, uEnvironment.fog, length(input.vFrag - cam_pos));
}
