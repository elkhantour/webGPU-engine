// Attribute declarations
import core.types;
import core.transform;
import bindings.scene;

struct VertexOut
{
    float4 Position : SV_Position;
    [[vk::location(0)]] float3 vCol : TEXCOORD0;
    [[vk::location(1)]] float2 vUv : TEXCOORD1;
};


// Vertex shader

[shader("vertex")]
VertexOut vs_main(VertexIn input, uint instance_id : SV_InstanceID)
{
    RenderObject obj = instance_object(instance_id);
    View view = uView;

    // Final matrix: Projection * View
    float4x4 cam = view.view_projection;

    VertexOut output;
    output.Position = mul(mul(cam, obj.world_transform), float4(input.aPos, 1.0));
    output.vCol = input.aCol;
    output.vUv = input.aUv;

    return output;
}

// Fragment shader

[shader("fragment")]
float4 fs_main(VertexOut input) : SV_Target0
{
    return float4(input.vCol, 1.0);
}
