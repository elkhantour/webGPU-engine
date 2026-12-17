module types;

// ---------------------------------------------------------------------------
// Types shared by (almost) every pass: the standard mesh vertex and the three
// view uniform.
//
// Matrices are declared `column_major` so that the memory layout matches
// WGSL / cglm (columns contiguous). This makes the modules independent of the
// -matrix-layout-* compiler flag. In Slang code use `mul(M, v)` as usual.
// NOTE: struct members must be `public` to be visible from importing modules.
// ---------------------------------------------------------------------------

public struct VertexIn {
  [[vk::location(0)]]
  public float3 aPos : POSITION;
  [[vk::location(1)]]
  public float3 aNorm : NORMAL;
  [[vk::location(2)]]
  public float4 aTan : TANGENT;
  [[vk::location(3)]]
  public float3 aCol : COLOR;
  [[vk::location(4)]]
  public float2 aUv : TEXCOORD0;
};

public static const uint INSTANCE_INDEX_NONE = 0xFFFFFFFF;

// ---- GPU buffers (bindings/instance.slang) --------------------------------

// Engine mesh pool, one per mesh. Mirrors MeshUniform (runtime/mesh/ubo.h),
// 112 bytes.
public struct MeshData {
  public column_major float4x4 world;
  public float4 aabb_min; // world bounds, w unused
  public float4 aabb_max;
  public uint probe_index; // INSTANCE_INDEX_NONE = none
  public uint plane_index; // INSTANCE_INDEX_NONE = none
  public uint _pad0;
  public uint _pad1;
};

// Bucket instance, one per draw of a mesh. Mirrors InstanceRef
// (backend/instances.h), 16 bytes.
public struct InstanceRef {
  public uint mesh;     // into the mesh pool
  public uint batch;    // draw batch of the bucket
  public uint material; // material pool slot
  public uint _pad;
};

// ---- what shaders get (instance_object / instance_info) -------------------

public struct RenderObject {
  public column_major float4x4 world_transform;
};

public struct InstanceInfo {
  public uint probe_index; // into ProbeList,         INSTANCE_INDEX_NONE = none
  public uint plane_index; // into reflection planes, INSTANCE_INDEX_NONE = none
  public uint material_id; // material pool slot
  public uint _pad;
};

// One rendered view: main camera + viewport, a light, a probe face.
// Mirrors ViewUniform (runtime/view/uniform.h), 256 bytes.
public struct View {
  public column_major float4x4 view_projection;
  public column_major float4x4 view;
  public column_major float4x4 projection;
  public float4 position;
  public float4 lookat;
  public float4 size; // width, height, 1 / width, 1 / height
  public float near_clip;
  public float far_clip;
  public uint mode;
  public uint _pad;
};
