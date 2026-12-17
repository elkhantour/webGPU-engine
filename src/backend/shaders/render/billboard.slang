#include "include/bind_layouts.h"
import core.types;
import core.transform;
import bindings.scene;

[[vk::binding(0, MATERIAL_GROUP)]] Texture2D<float4>   billboard_texture;
[[vk::binding(1, MATERIAL_GROUP)]] SamplerState        texture_sampler;
// C side: BillboardMaterialUniform (runtime/material/uniform.h)
struct BillboardMaterial
{
    uint   size_mode;  // 0: constant screen size, 1: world size
    float  pixel_size; // screen size mode only
    float2 _pad;
};

[[vk::binding(2, MATERIAL_GROUP)]] ConstantBuffer<BillboardMaterial> uBillboard;

struct VertexOut
{
    float4 Position : SV_Position;
    [[vk::location(0)]] float3 vCol : COLOR;
    [[vk::location(1)]] float2 vUv  : TEXCOORD0;
};

[shader("vertex")]
VertexOut vs_main(VertexIn input, uint instance_id : SV_InstanceID)
{
    RenderObject obj = instance_object(instance_id);
    float3 object_pos = object_position(obj).xyz;
    View view = uView;

    float3 look = normalize(view.position.xyz - object_pos);
    float3 worldUp = float3(0.0, 1.0, 0.0);

    float3 scale = model_scale(obj.world_transform);
    float scale_factor = 1.0;

    if (uBillboard.size_mode == 0u)
    {
        float4 view_pos = mul(view.view, float4(object_pos, 1.0));

        float2 pixel_size_ndc = 2.0 / float2(view.size.x, view.size.y);
        float2 ndc_size = pixel_size_ndc * uBillboard.pixel_size;

        // convert ndc -> world space scale
        scale_factor = view_pos.z * -ndc_size.y;
    }

    float3 flatToCamera = normalize(float3(look.x, 0.0, look.z));
    float3 right = normalize(cross(worldUp, flatToCamera));
    float3 up = cross(look, right);

    float3 local_position = input.aPos.x * right * scale.x * scale_factor
                          + input.aPos.z * up    * scale.z * scale_factor;
    float3 world_position = object_pos + local_position;

    VertexOut output;
    output.Position = world_to_clip(view, float4(world_position, 1.0));
    output.vCol = input.aCol;
    output.vUv  = input.aUv;
    return output;
}

[shader("fragment")]
float4 fs_main(VertexOut input) : SV_Target
{
    return billboard_texture.Sample(texture_sampler, input.vUv);
}
