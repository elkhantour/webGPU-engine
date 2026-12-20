#include "include/bind_layouts.h"
import core.types;
import core.transform;
import bindings.scene;

struct MaterialParams {
  float blur; // reserved (blur path disabled)
};

[[vk::binding(0, MATERIAL_GROUP)]]
TextureCube<float4> skybox_texture;
[[vk::binding(1, MATERIAL_GROUP)]]
SamplerState skybox_sampler;
[[vk::binding(2, MATERIAL_GROUP)]]
ConstantBuffer<MaterialParams> uMaterial;

struct VertexOut {
  float4 vPos : SV_Position;
  [[vk::location(0)]]
  float3 vDir : TEXCOORD0;
};

[shader("vertex")]
VertexOut vs_main([[vk::location(0)]] float3 position: POSITION) {
  // follow the camera but infinitely far (rotation only, no translation)
  float4x4 rot_only_view = remove_translation(uView.view);

  VertexOut output;
  output.vDir = position;
  output.vPos =
      mul(uView.projection, mul(rot_only_view, float4(position, 1.0)));
  return output;
}

[shader("fragment")]
float4 fs_main(VertexOut input) : SV_Target {
  return skybox_texture.Sample(skybox_sampler, normalize(input.vDir));
}
