#include "include/bind_layouts.h"
import core.types;
import core.transform;
import bindings.scene;

struct MaterialParams
{
    float4 color;
    float  fixedScale;
};

[[vk::binding(0, MATERIAL_GROUP)]]
ConstantBuffer<MaterialParams> uMaterial;

struct VertexOut {
  float4 Position : SV_Position;
  [[vk::location(0)]]
  float3 vCol : COLOR;
};

[shader("vertex")]
VertexOut vs_main(VertexIn input, uint instance_id : SV_InstanceID) {
  RenderObject obj = instance_object(instance_id);
  float4 object_pos = object_position(obj);
  View view = uView;

  float fixed_scale = uMaterial.fixedScale;

  float4 world_pos = local_to_world(obj, input.aPos);

  float4 cam_to_mesh = normalize(object_pos - view.position);
  float4 fixed_origin = view.position + cam_to_mesh * fixed_scale;
  float4 offset = world_pos - object_pos;

  // 0 = world position; 1 = fixed position
  float4 blend_pos =
      lerp(world_pos, fixed_origin + offset, clamp(fixed_scale, 0.0, 1.0));

  VertexOut output;
  output.Position = mul(view.projection, mul(view.view, blend_pos));
  output.vCol = input.aCol;
  return output;
}

// NOTE: unlit.wgsl had no fragment shader (it was used for vertex-only passes
// or the color came from elsewhere). Add one here if needed, e.g.:
[shader("fragment")]
float4 fs_main(VertexOut i) : SV_Target { return uMaterial.color; }
