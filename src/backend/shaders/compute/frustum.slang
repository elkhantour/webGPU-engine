// slangc frustum.slang -target wgsl -entry frustumMain -stage compute -o frustum.wgsl

struct FrustumParams {
    float4 planes[6];      // xyz = inward normal, w = distance
    uint   instance_count;
    uint   _pad0;
    uint   _pad1;
    uint   _pad2;
};

struct AABB {
    float3 center;
    uint   batch;
    float3 extents;        // half-size
    uint   _pad;
};

[[vk::binding(0, 0)]] ConstantBuffer<FrustumParams> params;
[[vk::binding(1, 0)]] StructuredBuffer<AABB>        bounds;         // world-space
[[vk::binding(2, 0)]] RWStructuredBuffer<uint>      visible;        // all batches
[[vk::binding(3, 0)]] RWStructuredBuffer<Atomic<uint>> draw_args;   // 5 x u32 per batch
[[vk::binding(4, 0)]] StructuredBuffer<uint>        batch_offsets;  // region start per batch

[shader("compute")]
[numthreads(64, 1, 1)]   // keep in sync with FRUSTUM_WORKGROUP
void main(uint3 tid : SV_DispatchThreadID)
{
    uint id = tid.x;
    if (id >= params.instance_count)
        return;

    AABB b = bounds[id];

    [unroll]
    for (int i = 0; i < 6; ++i)
    {
        float3 n = params.planes[i].xyz;
        float  d = params.planes[i].w;

        // outside if even the farthest corner along n is behind the plane
        if (dot(n, b.center) + d + dot(abs(n), b.extents) < 0.0)
            return;
    }

    // add() returns the value before the increment, same as InterlockedAdd's `original`
    uint slot = draw_args[b.batch * 5 + 1].add(1); // instanceCount
    visible[batch_offsets[b.batch] + slot] = id;
}
