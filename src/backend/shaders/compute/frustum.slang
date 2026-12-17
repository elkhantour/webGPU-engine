// slangc frustum.slang -target wgsl -entry frustumMain -stage compute -o
// frustum.wgsl

struct FrustumParams {
  float4 planes[6]; // xyz = inward normal, w = distance
  uint instance_count;
  uint _pad0;
  uint _pad1;
  uint _pad2;
};

// Mirrors MeshUniform (runtime/mesh/ubo.h) / MeshData (core/types.slang)
struct MeshData {
  column_major float4x4 world;
  float4 aabb_min; // world bounds, w unused
  float4 aabb_max;
  uint probe_index;
  uint plane_index;
  uint _pad0;
  uint _pad1;
};

// Mirrors InstanceRef (backend/instances.h)
struct InstanceRef {
  uint mesh;  // into meshes
  uint batch; // draw batch of the bucket
  uint material;
  uint _pad;
};

[[vk::binding(0, 0)]]
ConstantBuffer<FrustumParams> params;
[[vk::binding(1, 0)]]
StructuredBuffer<MeshData> meshes; // engine mesh pool
[[vk::binding(2, 0)]]
StructuredBuffer<InstanceRef> instances; // bucket instances
[[vk::binding(3, 0)]]
RWStructuredBuffer<uint> visible; // all batches
[[vk::binding(4, 0)]]
RWStructuredBuffer<Atomic<uint>> draw_args; // 5 x u32 per batch
[[vk::binding(5, 0)]]
StructuredBuffer<uint> batch_offsets; // region start per batch

[shader("compute")]
[numthreads(64, 1, 1)] // keep in sync with FRUSTUM_WORKGROUP
void main(uint3 tid: SV_DispatchThreadID) {
  uint id = tid.x;
  if (id >= params.instance_count)
    return;

  InstanceRef ref = instances[id];
  MeshData mesh = meshes[ref.mesh];

  float3 center = 0.5 * (mesh.aabb_min.xyz + mesh.aabb_max.xyz);
  float3 extents = 0.5 * (mesh.aabb_max.xyz - mesh.aabb_min.xyz);

  
  [unroll]
  for (int i = 0; i < 6; ++i) {
    float3 n = params.planes[i].xyz;
    float d = params.planes[i].w;

    // outside if even the farthest corner along n is behind the plane
    float shrink = (i < 4) ? 1000.0f : 0.0;   // left, right, bottom, top only

    if (dot(n, center) + d + dot(abs(n), extents) < 0.0)
      return;
  }

  // add() returns the value before the increment
  uint slot = draw_args[ref.batch * 5 + 1].add(1); // instanceCount
  visible[batch_offsets[ref.batch] + slot] = id;
}
