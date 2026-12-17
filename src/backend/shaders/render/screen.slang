#include "include/bind_layouts.h"
import core.types;
import core.transform;
import bindings.instance;

// Screen-space quad: doesn't read the scene group (0); its pipeline layout
// puts an empty group there. Instances at group 1, texture at group 2.

struct TextureCoordinates
{
    float2 offset;
    float2 scale;
    float4 color;
};

[[vk::binding(0, MATERIAL_GROUP)]] Texture2D<float4>                    screen_texture;
[[vk::binding(1, MATERIAL_GROUP)]] SamplerState                         texture_sampler;
[[vk::binding(2, MATERIAL_GROUP)]] ConstantBuffer<TextureCoordinates>   uTexture;

struct VertexOut
{
    float4 Position : SV_Position;
    [[vk::location(0)]] float3 vCol : COLOR;
    [[vk::location(1)]] float2 vUv  : TEXCOORD0;
};

[shader("vertex")]
VertexOut vs_main(VertexIn input, uint instance_id : SV_InstanceID)
{
    float4 model_pos = local_to_world(instance_object(instance_id), input.aPos);

    VertexOut output;
    output.Position = float4(model_pos.xz, 0.0, 1.0);
    output.vCol = input.aCol;
    output.vUv  = input.aUv;
    return output;
}

[shader("fragment")]
float4 fs_main(VertexOut input) : SV_Target
{
    float4 tex = screen_texture.Sample(texture_sampler, input.vUv * uTexture.scale + uTexture.offset);
    return lerp(uTexture.color, tex, tex.a);
}
