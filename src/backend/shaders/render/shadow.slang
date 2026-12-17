#include "include/bind_layouts.h"
import core.types;
import core.math;
import core.transform;
import bindings.scene;

// group 0: the light's view (same View struct as every pass),
// group 1: instances. No material: the layout stops at group 1.

struct VertexOut {
  float4 vPosition : SV_Position;
};

[shader("vertex")]
VertexOut vs_main(VertexIn input, uint instance_id : SV_InstanceID) {
  float4 model = local_to_world(instance_object(instance_id), input.aPos);

  VertexOut output;
  output.vPosition = mul(uView.view_projection, model);
  return output;
}

[shader("fragment")]
float4 fs_main(VertexOut input) : SV_Target {
  float depth = linearize_depth(input.vPosition.z, 0.1, 100.0);
  return float4(float3(depth), 1.0);
  // NOTE: with an orthographic projection z is already linear.
}
