#ifndef _RENDER_PASS_BUCKET_H_
#define _RENDER_PASS_BUCKET_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <webgpu/webgpu.h>

#include "backend/compute/frustum.h"
#include "backend/instances.h"
#include "backend/mesh_config.h"
#include "backend/shaders/shaders.h"
#include "backend/shaders/include/bind_layouts.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/mesh.h"
#include "backend/pipeline/render.h"
#include "utils/defines.h"
#include "utils/stli.h"

/**
   A bucket = one pipeline + shader inside a render pass, drawing its meshes
   with GPU frustum culling and one DrawIndexedIndirect per batch.
 */

enum {
  RENDER_PASS_MAX_DRAW_LIST = 32,                // max buckets per pass
  RENDER_PASS_BUCKET_MIN_INSTANCE_CAPACITY = 32, // min GPU instance buffers
  RENDER_PASS_BUCKET_MIN_REGION = 16, // min visible slots reserved per batch
};

typedef enum {
  RenderPassBucketAcceptStatus_Accepted,
  RenderPassBucketAcceptStatus_Hidden,
  RenderPassBucketAcceptStatus_Unmatch_DrawMode,
  RenderPassBucketAcceptStatus_Unmatch_Layer,
  RenderPassBucketAcceptStatus_Unmatch_Pipeline,
  RenderPassBucketAcceptStatus_Undefined_Material, // no material in the slot
  RenderPassBucketAcceptStatus_Outline,
  RenderPassBucketAcceptStatus_Unmatch_Flags,
} RenderPassBucketAcceptStatus;

/**
   What changed in a bucket since the last sync. Mesh add/remove only flags
   things; the GPU work happens once in render_pass_bucket_sync(), before the
   frame's command encoder is created. Per-slot data changes are tracked by
   the Instances dirty range, not here.
 */
typedef enum {
  RenderPassBucketDirty_None = 0,
  RenderPassBucketDirty_Batches = 1 << 0,  // batch set or regions changed
  RenderPassBucketDirty_Capacity = 1 << 1, // GPU instances buffer too small
} RenderPassBucketDirty;

/*

  INSTANCING DATA FLOW (per bucket)

   CPU                                     GPU
   ---                                     ---
   draw_batch_list [batch]
     material, va, vi, index_count     ──> one DrawIndexedIndirect per batch

   engine mesh pool (EngineUBO.mesh, shared by every bucket)
     MeshUniform [mesh] world, bounds,  ──> meshes    (group 1 binding 0)
                        probe, plane        written by the mesh itself when it
                                            moves: buckets never see it

   instances (Instances, SoA)
     ref     [i]  mesh, batch, material ──> instances (group 1 binding 2)
     mesh_id [i]  CPU only
     dirty range  only on add / remove / refresh

   frustrum (FrustumPass, owns)
     reads meshes + instances
     visible   [batch regions] ───────────> visible   (group 1 binding 1)
     draw_args [batch]  instanceCount written by the cull shader

   Vertex shader:  slot = visible[ instance_index ]
                   mesh = meshes[ instances[ slot ].mesh ]
   (instance_index = firstInstance + i, firstInstance = batch region start)

   BIND GROUPS (who binds what, how often)

     pass     group 0 scene (+ 3 environment)  once per render pass (core.h)
     bucket   group 1 instances                once per bucket
     batch    group 2 material                 per batch (Material type only)

   Group order is fixed for every mesh pipeline (bind_layouts.h).

   The bucket never binds view / scene / environment: the pass binds them
   right after BeginRenderPass and they stay bound across pipeline changes.

 */

/*
  Bind group slots the bucket itself sets. Must match the shaders' layout.

  Slots are inferred from the bucket type: descriptors only pick a type, and
  each type's draw function binds its groups at these fixed indices.

  If a future pipeline needs its groups elsewhere, switch to an explicit
  per-bucket layout instead of adding constants, e.g. a union keyed by type:

    union {
      struct { uint8_t material_index; } material;
      struct { uint8_t _unused; } geometry;
    } slots;

  filled from the descriptor and read by the draw functions.
*/
enum {
  RENDER_PASS_BUCKET_GROUP_INSTANCE = INSTANCE_GROUP,          // 1, every type
  RENDER_PASS_BUCKET_MATERIAL_GROUP_MATERIAL = MATERIAL_GROUP, // 2, Material
};

/* What kind of pipeline a bucket draws with. Every batch of a bucket shares
   the pipeline, so the type is per bucket: it picks the draw function, which
   knows which bind groups to set and where. */
typedef enum {
  RenderPassBucketType_Material, // pbr, textured, reflection: + material
  RenderPassBucketType_Geometry, // shadow, depth prepass: geometry only
  RenderPassBucketType_Custom,   // descriptor provides custom_draw
} RenderPassBucketType;

typedef struct RenderPassBucket RenderPassBucket;

/* Draws every batch of a bucket. Pipeline, instance group and the pass's
   groups are already bound; it only binds what changes per batch. */
typedef void (*render_pass_bucket_draw_callback)(WGPURenderPassEncoder,
                                                 const RenderPassBucket *,
                                                 WGPUBuffer draw_args,
                                                 size_t batch_count);

typedef struct {
  // hot
  // Material type only, NULL otherwise.
  const WGPUBindGroup *material;
  WGPUBuffer vertex_attribute;
  WGPUBuffer index_attribute;

  // cold: bookkeeping
  uint32_t index_count;
  uint32_t count;    // instances currently using this batch
  uint32_t capacity; // visible slots reserved in the frustum pass
} DrawBatch;


struct RenderPassBucket {
  RenderPipelineType pipeline;
  MeshTopologyType topology;
  MeshMaterialSlot material; // Material type only
  RendererMeshFlag required_flags;
  bool any_pipeline;

  RenderPassBucketType type;
  render_pass_bucket_draw_callback draw; // resolved from type at init

  // one batch per unique (material, vertex, index) for the Material type,
  // per unique (vertex, index) otherwise
  STATIC_LIST(DrawBatch, FRUSTUM_BATCH_CAPACITY) draw_batch_list;

  Instances instances;   // CPU per-instance data (SoA)
  uint32_t gpu_capacity; // slots in the `instances` GPU buffer

  WGPUBuffer refs;      // InstanceRef[gpu_capacity], lent to frustrum
  FrustumPass frustrum; // owns visible + draw args (batch_count 0 = not built)
  FrustumPlanes planes; // last planes, re-applied after a frustum rebuild
  WGPUBindGroup instance_bindgroup; // meshes + frustrum visible + instances

  uint32_t dirty; // RenderPassBucketDirty
};

typedef STATIC_LIST(RenderPassBucket,
                    RENDER_PASS_MAX_DRAW_LIST) RenderPassBucketList;

typedef struct {
  RenderPipelineType pipeline;
  MeshTopologyType topology;
  RenderPassBucketType type;
  MeshMaterialSlot material;
  RendererMeshFlag required_flags;
  bool any_pipeline;
  render_pass_bucket_draw_callback custom_draw;
} RenderPassBucketDescriptor;

typedef struct {
  RenderPassBucketDescriptor entries[RENDER_PASS_MAX_DRAW_LIST];
  size_t count;
} RenderPassBucketListDescriptor;

EXTERN_C_BEGIN

/* === Lifecycle === */

void render_pass_bucket_init(RenderPassBucket *,
                             const RenderPassBucketDescriptor *);
void render_pass_bucket_destroy(RenderPassBucket *);

void render_pass_draw_list_copy(const RenderPassBucketListDescriptor *,
                                RenderPassBucketList *);

/* === Mesh pool ===
   The engine mesh pool buffer every bucket reads (group 1 + frustum). Set
   once by the engine after creating it: buckets are created by the renderer
   before the engine pools exist. */
void render_pass_bucket_set_mesh_pool(WGPUBuffer, uint32_t capacity);

/* === Meshes / sync === */

/* The one pipeline a mesh is drawn with in a draw mode. Fixed meshes (gizmos,
   editor meshes) keep their own pipeline in every mode. */
RenderPipelineType render_pass_mesh_pipeline(const Mesh *, RendererDrawMode);

RenderPassBucketAcceptStatus
render_pass_bucket_accepts(Mesh *mesh, const RenderPassBucket *bucket,
                           const RendererDrawMode mode, const size_t layer);

bool render_pass_bucket_add_mesh(RenderPassBucket *bucket, Mesh *mesh);
bool render_pass_bucket_remove_mesh(RenderPassBucket *bucket, Mesh *mesh);

/* re-evaluate a mesh already in the bucket: remove, re-batch or refresh */
bool render_pass_bucket_refresh_mesh(RenderPassBucket *bucket, Mesh *mesh,
                                     RendererDrawMode mode,
                                     RendererLayer layer);

bool render_pass_bucket_toggle_mesh(RenderPassBucket *bucket, Mesh *mesh,
                                    RendererDrawMode mode, RendererLayer layer,
                                    bool remove_all);

void render_pass_bucket_set_planes(RenderPassBucket *, const FrustumPlanes *);
void render_pass_bucket_sync(RenderPassBucket *);

/* === Draw functions, one per bucket type === */

void render_pass_bucket_draw_material(WGPURenderPassEncoder,
                                      const RenderPassBucket *,
                                      WGPUBuffer draw_args, size_t batch_count);

void render_pass_bucket_draw_geometry(WGPURenderPassEncoder,
                                      const RenderPassBucket *,
                                      WGPUBuffer draw_args, size_t batch_count);

EXTERN_C_END

#endif
