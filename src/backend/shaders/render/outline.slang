import core.types;
import core.transform;
import bindings.scene;

struct VertexOut
{
    float4 Position : SV_Position;
    [[vk::location(0)]] float3 vCol : COLOR;
};

[shader("vertex")]
VertexOut vs_main(VertexIn input, uint instance_id : SV_InstanceID)
{
    RenderObject obj = instance_object(instance_id);
    View view = uView;

    float thickness = 0.0015;

    // world space
    float4 worldPos  = local_to_world(obj, input.aPos);
    float3 worldNorm = normalize(local_to_world_dir(obj, input.aNorm));

    // view space
    float3 viewPos  = mul(view.view, worldPos).xyz;
    float3 viewNorm = normalize(mul(view.view, float4(worldNorm, 0.0)).xyz);

    // inflate along the view-space normal, scaled by distance so the outline
    // keeps a constant on-screen thickness
    float dist = length(viewPos);
    float3 inflatedViewPos = viewPos + viewNorm * (thickness * dist);

    VertexOut output;
    output.Position = mul(view.projection, float4(inflatedViewPos, 1.0));
    output.vCol = input.aCol;
    return output;
}

[shader("fragment")]
float4 fs_main(VertexOut input) : SV_Target
{
    return float4(1.0, 0.0, 0.0, 1.0);
}
