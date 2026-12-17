#include "include/bind_layouts.h"
import core.types;
import core.math;
import core.fog;
import bindings.scene;
import lighting.lights;
import lighting.probes;
import lighting.material;
import lighting.forward;
import lighting.ibl;
import lighting.shadows;
import materials.pbr_surface;

// ---- material (group 2) ----------------------------------------------------
[[vk::binding(0, MATERIAL_GROUP)]]
Texture2D<float4> diffuse_texture;
[[vk::binding(1, MATERIAL_GROUP)]]
Texture2D<float4> metallic_texture;
[[vk::binding(2, MATERIAL_GROUP)]]
Texture2D<float4> normal_texture;
[[vk::binding(3, MATERIAL_GROUP)]]
Texture2D<float4> emissive_texture;
[[vk::binding(4, MATERIAL_GROUP)]]
Texture2D<float4> occlusion_texture;
[[vk::binding(5, MATERIAL_GROUP)]]
SamplerState linear_sampler;
[[vk::binding(6, MATERIAL_GROUP)]]
ConstantBuffer<PBRMaterial> uPBR;

// ---- environment (group 3) -------------------------------------------------
[[vk::binding(0, ENVIRONMENT_GROUP)]]
ConstantBuffer<Environment> uEnvironment;
[[vk::binding(1, ENVIRONMENT_GROUP)]]
ConstantBuffer<LightList> uLights;
[[vk::binding(2, ENVIRONMENT_GROUP)]]
ConstantBuffer<ProbeList> uProbes;
[[vk::binding(3, ENVIRONMENT_GROUP)]]
PointShadowMaps point_shadow_maps;
[[vk::binding(4, ENVIRONMENT_GROUP)]]
DirectionalShadowMaps directional_shadow_maps;
[[vk::binding(5, ENVIRONMENT_GROUP)]]
ShadowSampler
    shadow_sampler; // comparison sampler (depth) or plain sampler (colour)
[[vk::binding(6, ENVIRONMENT_GROUP)]]
Texture2DArray<float4> probe_reflection_plane_texture;
[[vk::binding(7, ENVIRONMENT_GROUP)]]
TextureCubeArray<float4> probe_reflection_grid_texture;
[[vk::binding(8, ENVIRONMENT_GROUP)]]
TextureCube<float4> skybox_texture;

[shader("vertex")]
PbrVertexOut vs_main(VertexIn input, uint instance_id: SV_InstanceID) {
  return pbr_vertex(input, instance_object(instance_id), uView);
}

[shader("fragment")]
float4 fs_main(PbrVertexOut input) : SV_Target {

  View view = uView;
  float3 cam_pos = view.position.xyz;
  float2 uv = input.vUv;

  float4 albedo = diffuse_texture.Sample(linear_sampler, uv);
  float4 metallic = metallic_texture.Sample(linear_sampler, uv);
  float4 normal = normal_texture.Sample(linear_sampler, uv);
  float4 occlusion = occlusion_texture.Sample(linear_sampler, uv);
  float4 emissive = emissive_texture.Sample(linear_sampler, uv);

  Material material =
      create_material(albedo, metallic, normal, occlusion, emissive, uPBR);

  if (material.alpha < uPBR.alpha_threshold)
    discard;

  float3 world_normal = tbn_transform(input.vTangent, input.vBitangent,
                                      input.vNormal, material.normal);
  // direct + ambient lights
  DirectLighting direct =
      accumulate_lights(material, uLights, input.vFrag, world_normal, cam_pos);
  float3 ambient = direct.ambient;

  // reflection IBL
  float3 V = normalize(cam_pos - input.vFrag);
  float4 plane_reflection = float4(0.0);
  // TODO: planar reflection (disabled). The plane assigned to this instance
  // is instance_info(slot).plane_index (pass the slot from the vertex stage):
  //   uv = compute_reflection_uv(uView.projection,
  //   uProbes.reflection_plane[i].view, vFrag) plane_reflection =
  //   probe_reflection_plane_texture.SampleLevel(linear_sampler,
  //                          float3(uv, texture_layer), 0)
  //   plane_reflection.a *= saturate(dot(world_normal, plane.normal)) / 1.3;
  ambient += compute_ibl(material, world_normal, V, skybox_texture,
                         linear_sampler, plane_reflection);

  // shadows
  float point_shadow = point_shadow_factor(uLights, point_shadow_maps,
                                           shadow_sampler, input.vFrag);
  float spot_shadow = spot_shadow_factor(uLights, directional_shadow_maps,
                                         shadow_sampler, input.vFrag);
  float sun_shadow = sun_shadow_factor(uLights, directional_shadow_maps,
                                       shadow_sampler, input.vFrag);
  float3 combined_shadow =
      lerp(float3(min(direct.ambient_intensity, 1.0)), float3(1.0),
           point_shadow + sun_shadow); // spot_shadow

  float4 combined =
      float4((ambient + direct.Lo * combined_shadow) + material.emissive, 1.0);

  // return apply_fog(combined, uEnvironment.fog, length(input.vFrag -
  // cam_pos));

  return combined;
}
