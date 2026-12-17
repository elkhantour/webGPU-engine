#include "bucket.h"

#include <cglm/util.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "backend/context.h"
#include "backend/instances.h"
#include "backend/logger.h"
#include "backend/mesh_config.h"
#include "backend/registry.h"
#include "backend/resource_manager.h"
#include "backend/shaders/core.h"
#include "runtime/mesh/core.h"
#include "runtime/mesh/material.h"
#include "runtime/mesh/topology/base.h"
#include "runtime/mesh/topology/boundbox.h"
#include "runtime/mesh/topology/wireframe.h"
#include "runtime/mesh/ubo.h"
#include "runtime/pipeline/render.h"
#include "runtime/shader/core.h"
#include "utils/stli.h"
#include "webgpu/webgpu.h"

/* engine mesh pool, see render_pass_bucket_set_mesh_pool */
// TODO: Put it in the render pass
static WGPUBuffer g_mesh_pool = NULL;
static uint32_t g_mesh_pool_capacity = 0;

void render_pass_bucket_set_mesh_pool(WGPUBuffer buffer, uint32_t capacity) {
  g_mesh_pool = buffer;
  g_mesh_pool_capacity = capacity;
}

/* ===================================================================== */
/* === BUCKET: lifecycle =============================================== */
/* ===================================================================== */

void render_pass_draw_list_copy(const RenderPassBucketListDescriptor *src,
                                RenderPassBucketList *dest) {

  size_t count = glm_imin(src->count, RENDER_PASS_MAX_DRAW_LIST);
  dest->count = count;

  for (size_t i = 0; i < count; i++) {
    const RenderPassBucketDescriptor *s = &src->entries[i];
    render_pass_bucket_init(&dest->entries[i], s);
  }
}

/* CPU side only: GPU buffers and the frustum pass are created lazily by
   render_pass_bucket_sync() once the bucket.has meshes. */
static const render_pass_bucket_draw_callback BUCKET_DRAW[] = {
    [RenderPassBucketType_Material] = render_pass_bucket_draw_material,
    [RenderPassBucketType_Geometry] = render_pass_bucket_draw_geometry,
};

void render_pass_bucket_init(RenderPassBucket *bucket,
                             const RenderPassBucketDescriptor *desc) {

  memset(bucket, 0, sizeof(*bucket));

  bucket->pipeline = desc->pipeline;
  bucket->topology = desc->topology;
  bucket->material = desc->material;
  bucket->required_flags = desc->required_flags;
  bucket->any_pipeline = desc->any_pipeline;

  // type -> draw function, once
  bucket->type = desc->type;
  if (desc->type == RenderPassBucketType_Custom) {
    bucket->draw = desc->custom_draw;
    if (!bucket->draw) {
      logger_add(LoggerFlag_Error,
                 "Render pass bucket: Custom type without custom_draw, "
                 "falling back to Geometry.");
      bucket->type = RenderPassBucketType_Geometry;
      bucket->draw = render_pass_bucket_draw_geometry;
    }
  } else {
    bucket->draw = BUCKET_DRAW[desc->type];
  }

  STLI_CREATE(&bucket->draw_batch_list, sizeof(DrawBatch),
              "Bucket Draw Batches");

  if (instances_init(&bucket->instances,
                     RENDER_PASS_BUCKET_MIN_INSTANCE_CAPACITY) !=
      InstancesStatus_Success)
    logger_add(LoggerFlag_Error, "Render pass bucket: instances init failed.");
}

void render_pass_bucket_destroy(RenderPassBucket *bucket) {

  if (bucket->instance_bindgroup) {
    wgpuBindGroupRelease(bucket->instance_bindgroup);
    bucket->instance_bindgroup = NULL;
  }

  if (bucket->frustrum.batch_count)
    compute_pass_frustum_destroy(&bucket->frustrum);
  memset(&bucket->frustrum, 0, sizeof(bucket->frustrum));

  if (bucket->refs)
    rem_destroy_buffer(&bucket->refs);
  bucket->gpu_capacity = 0;

  instances_destroy(&bucket->instances);

  bucket->draw_batch_list.count = 0;
  bucket->dirty = RenderPassBucketDirty_None;
}

/* ===================================================================== */
/* === BUCKET: mesh adapter ============================================ */
/* ===================================================================== */

/*
  The geometry of `mesh` this bucket draws. Read once, when the batch is
  built (add / refresh), never during the draw loop.
*/
static MeshTopology bucket_mesh_topology(const RenderPassBucket *bucket,
                                         Mesh *mesh) {
  switch (bucket->topology) {
  case MeshTopologyType_Wireframe:
    return mesh_topology_wireframe_vertex(&mesh->topology.wireframe);
  case MeshTopologyType_BoundingBox:
    return mesh_topology_boundbox_vertex(&mesh->topology.boundbox);
  case MeshTopologyType_Base:
  default:
    return mesh_topology_base_vertex(&mesh->topology.base);
  }
}

/* material bind group this bucket draws `mesh` with, NULL for Geometry */
static const WGPUBindGroup *bucket_mesh_material(const RenderPassBucket *bucket,
                                                 const Mesh *mesh) {
  return bucket->type == RenderPassBucketType_Material
             ? mesh_material_bindgroup(mesh, bucket->material)
             : NULL;
}

/* InstanceRef.material: the material's pool slot (0 for legacy shaders) */
static uint32_t bucket_mesh_material_id(const RenderPassBucket *bucket,
                                        const Mesh *mesh) {
  return bucket->type == RenderPassBucketType_Material
             ? mesh_material_id(mesh, bucket->material)
             : 0;
}

/*
  Geometry + material of a mesh, as a batch key.
  Per-instance data: instances.c (instances_insert_mesh,
  instances_set_mesh_ref).
*/
static bool bucket_batch_from_mesh(const RenderPassBucket *bucket, Mesh *mesh,
                                   DrawBatch *out) {

  const MeshTopology topo = bucket_mesh_topology(bucket, mesh);

  // only Material buckets key on (and bind) a material: otherwise meshes
  // sharing geometry share a batch
  *out = (DrawBatch){
      .material = bucket_mesh_material(bucket, mesh),
      .vertex_attribute = topo.attribute->buffer,
      .index_attribute = topo.index->buffer,
      .index_count = topo.index->count,
  };

  return out->vertex_attribute && out->index_attribute && out->index_count;
}

/* ===================================================================== */
/* === BUCKET: batches ================================================= */
/* ===================================================================== */

static inline uint32_t next_pow2(uint32_t v) {
  if (v <= 1)
    return 1;
  v--;
  v |= v >> 1;
  v |= v >> 2;
  v |= v >> 4;
  v |= v >> 8;
  v |= v >> 16;
  return v + 1;
}

static uint32_t bucket_find_batch(const RenderPassBucket *bucket,
                                  const DrawBatch *key) {
  for (uint32_t i = 0; i < bucket->draw_batch_list.count; i++) {
    const DrawBatch *b = &bucket->draw_batch_list.entries[i];
    if (b->material == key->material &&
        b->vertex_attribute == key->vertex_attribute &&
        b->index_attribute == key->index_attribute)
      return i;
  }
  return UINT32_MAX;
}

/* swap-remove batch `b`; instances of the last batch get remapped to `b` */
static void bucket_remove_batch(RenderPassBucket *bucket, uint32_t b) {

  Instances *in = &bucket->instances;
  const uint32_t last = (uint32_t)--bucket->draw_batch_list.count;

  if (b != last) {
    bucket->draw_batch_list.entries[b] = bucket->draw_batch_list.entries[last];
    for (size_t slot = 0; slot < in->count; slot++)
      if (in->ref[slot].batch == last) {
        in->ref[slot].batch = b;
        instances_mark_dirty(in, slot);
      }
  }

  bucket->dirty |= RenderPassBucketDirty_Batches;
}

/* swap-remove the instance in `slot`, and its batch if it was the last one */
static void bucket_remove_slot(RenderPassBucket *bucket, size_t slot) {

  Instances *in = &bucket->instances;
  const uint32_t b = instances_batch(in, slot);

  instances_remove_slot(in, slot, NULL, NULL);

  DrawBatch *batch = &bucket->draw_batch_list.entries[b];
  if (--batch->count == 0)
    bucket_remove_batch(bucket, b);
}

/* ===================================================================== */
/* === BUCKET: GPU sync ================================================ */
/* ===================================================================== */

static void bucket_resize_gpu(RenderPassBucket *bucket) {

  uint32_t cap = next_pow2((uint32_t)bucket->instances.count);
  if (cap < RENDER_PASS_BUCKET_MIN_INSTANCE_CAPACITY)
    cap = RENDER_PASS_BUCKET_MIN_INSTANCE_CAPACITY;

  if (bucket->refs)
    rem_destroy_buffer(&bucket->refs);

  bucket->refs = rem_new_buffer(&(WGPUBufferDescriptor){
      .label = "Bucket Instances Buffer",
      .usage = WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst,
      .size = (uint64_t)cap * sizeof(InstanceRef),
  });

  bucket->gpu_capacity = cap;
}

static void bucket_rebuild_frustum(RenderPassBucket *bucket) {

  if (bucket->frustrum.batch_count)
    compute_pass_frustum_destroy(&bucket->frustrum);
  memset(&bucket->frustrum, 0, sizeof(bucket->frustrum));

  const uint32_t batch_count = (uint32_t)bucket->draw_batch_list.count;
  if (batch_count == 0)
    return;

  if (!g_mesh_pool) {
    logger_add(LoggerFlag_Error, "Render pass bucket: no mesh pool set "
                                 "(render_pass_bucket_set_mesh_pool).");
    return;
  }

  FrustumBatch batches[FRUSTUM_BATCH_CAPACITY];

  for (uint32_t i = 0; i < batch_count; i++) {
    DrawBatch *b = &bucket->draw_batch_list.entries[i];

    // headroom so adding a few instances doesn't rebuild every time
    uint32_t region = next_pow2(b->count);
    if (region < RENDER_PASS_BUCKET_MIN_REGION)
      region = RENDER_PASS_BUCKET_MIN_REGION;
    b->capacity = region;

    batches[i] = (FrustumBatch){
        .index_count = b->index_count,
        .first_index = 0, // each batch has its own index buffer
        .base_vertex = 0,
        .max_instances = region,
    };
  }

  const FrustumStatus status = compute_pass_frustum_create(
      &bucket->frustrum, &(FrustumPassDescriptor){
                             .label = "Render Pass Bucket Frustum",
                             .meshes = g_mesh_pool,
                             .mesh_capacity = g_mesh_pool_capacity,
                             .instances = bucket->refs,
                             .instance_capacity = bucket->gpu_capacity,
                             .batches = batches,
                             .batch_count = batch_count,
                         });

  if (status != FrustumStatus_Success) {
    memset(&bucket->frustrum, 0, sizeof(bucket->frustrum));
    return;
  }

  // create() zeroes the uniform: put the current planes back
  compute_pass_frustum_set_planes(&bucket->frustrum, &bucket->planes);
}

static void bucket_rebuild_instance_bindgroup(RenderPassBucket *bucket) {

  if (bucket->instance_bindgroup) {
    wgpuBindGroupRelease(bucket->instance_bindgroup);
    bucket->instance_bindgroup = NULL;
  }

  if (bucket->frustrum.batch_count == 0)
    return;

  // ADAPT: if your pipelines use explicit buckets, fetch it from there instead
  WGPURenderPipeline pipeline =
      (*std_render_pipeline(bucket->pipeline))->handle;
  WGPUBindGroupLayout bgl = wgpuRenderPipelineGetBindGroupLayout(
      pipeline, RENDER_PASS_BUCKET_GROUP_INSTANCE);

  WGPUBindGroupEntry entries[] = {
      {
          .binding = INSTANCE_MESHES_BINDING,
          .buffer = g_mesh_pool,
          .size = (uint64_t)g_mesh_pool_capacity * sizeof(MeshUniform),
      },
      {
          .binding = INSTANCE_VISIBLE_BINDING,
          .buffer = compute_pass_frustum_visible_indices(&bucket->frustrum),
          .size =
              (uint64_t)bucket->frustrum.visible_capacity * sizeof(uint32_t),
      },
      {
          .binding = INSTANCE_INSTANCES_BINDING,
          .buffer = bucket->refs,
          .size = (uint64_t)bucket->gpu_capacity * sizeof(InstanceRef),
      },
  };

  bucket->instance_bindgroup = wgpuDeviceCreateBindGroup(
      context_device(), &(WGPUBindGroupDescriptor){
                            .label = "Bucket Instance Bind Group",
                            .layout = bgl,
                            .entryCount = sizeof(entries) / sizeof(entries[0]),
                            .entries = entries,
                        });

  wgpuBindGroupLayoutRelease(bgl);
}

/* upload the Instances dirty range (refs only: transforms live in the pool) */
static void bucket_upload_slots(RenderPassBucket *bucket) {

  Instances *in = &bucket->instances;

  const size_t lo = in->dirty_min;
  const size_t hi = in->dirty_max < in->count ? in->dirty_max : in->count;

  if (lo < hi)
    rem_write_buffer(bucket->refs, (uint64_t)lo * sizeof(InstanceRef),
                     &in->ref[lo], (uint64_t)(hi - lo) * sizeof(InstanceRef),
                     REMWriteFlag_None);

  instances_clear_dirty(in);
}

/*
  Order matters:
    1. capacity  -> new instances buffer (+ full re-upload)
    2. batches   -> new frustum pass (borrows the instances from 1)
       or, capacity only -> frustum set_instances (re-binds them)
    3. either    -> instance bind group (instances from 1, visible from 2)
    4. dirty slots -> upload, then instance count
*/
void render_pass_bucket_sync(RenderPassBucket *bucket) {

  Instances *in = &bucket->instances;

  const uint32_t dirty = bucket->dirty;
  const bool slots_dirty = in->dirty_min < in->dirty_max;
  const bool count_changed = bucket->frustrum.instance_count != in->count;

  if (!dirty && !slots_dirty && !count_changed)
    return;

  // nothing left to draw: drop the frustum, keep buffers for reuse
  if (in->count == 0) {
    if (bucket->instance_bindgroup) {
      wgpuBindGroupRelease(bucket->instance_bindgroup);
      bucket->instance_bindgroup = NULL;
    }
    if (bucket->frustrum.batch_count)
      compute_pass_frustum_destroy(&bucket->frustrum);
    memset(&bucket->frustrum, 0, sizeof(bucket->frustrum));
    instances_clear_dirty(in);
    bucket->dirty = RenderPassBucketDirty_None;
    return;
  }

  // 1. new buffers are empty: everything has to go up again
  if (dirty & RenderPassBucketDirty_Capacity) {
    bucket_resize_gpu(bucket);
    in->dirty_min = 0;
    in->dirty_max = in->count;
  }

  // 2.
  if (dirty & RenderPassBucketDirty_Batches)
    bucket_rebuild_frustum(bucket);
  else if ((dirty & RenderPassBucketDirty_Capacity) &&
           bucket->frustrum.batch_count)
    compute_pass_frustum_set_instances(&bucket->frustrum, bucket->refs,
                                       bucket->gpu_capacity);

  // 3.
  if (dirty & (RenderPassBucketDirty_Capacity | RenderPassBucketDirty_Batches))
    bucket_rebuild_instance_bindgroup(bucket);

  // 4.
  bucket_upload_slots(bucket);

  if (bucket->frustrum.batch_count)
    compute_pass_frustum_set_instance_count(&bucket->frustrum,
                                            (uint32_t)in->count);

  bucket->dirty = RenderPassBucketDirty_None;
}

void render_pass_bucket_set_planes(RenderPassBucket *bucket,
                                   const FrustumPlanes *planes) {
  bucket->planes = *planes;
  if (bucket->frustrum.batch_count)
    compute_pass_frustum_set_planes(&bucket->frustrum, planes);
}

/* ===================================================================== */
/* === BUCKET: mesh filtering ========================================== */
/* ===================================================================== */

/**
   Should `mesh` be drawn by `bucket`, which lives in the pass for `layer`
   (pass index == layer bit) of draw mode `mode` (index)?
 */
// ADAPT: draw mode names, and move next to renderer_mesh_config_from_pipeline
RenderPipelineType render_pass_mesh_pipeline(const Mesh *mesh,
                                             RendererDrawMode mode) {

  const RendererMeshConfig *cfg = &mesh->render_config;
  if (cfg->flags & RendererMeshFlag_Fixed)
    return cfg->pipeline;
  // TODO we already put the pieline in the renderer/core
  switch (mode) {
  case RendererDrawMode_Solid:
    return RenderPipelineType_Solid;
    
  case RendererDrawMode_Wireframe:
  case RendererDrawMode_Boundbox:
    return RenderPipelineType_Line;
    
  default:
    return cfg->pipeline; // texture mode: the mesh's own pipeline
  }
}

RenderPassBucketAcceptStatus
render_pass_bucket_accepts(Mesh *mesh, const RenderPassBucket *bucket,
                           const RendererDrawMode mode, const size_t layer) {

  const RendererMeshConfig *cfg = &mesh->render_config;

  if (cfg->flags & RendererMeshFlag_Hidden)
    return RenderPassBucketAcceptStatus_Hidden;

  if (!(cfg->draw_mode & mode))
    return RenderPassBucketAcceptStatus_Unmatch_DrawMode;

  if ((cfg->flags & bucket->required_flags) != bucket->required_flags)
    return RenderPassBucketAcceptStatus_Unmatch_Flags;

  if (bucket->type == RenderPassBucketType_Material &&
      !mesh_has_material(mesh, bucket->material))
    return RenderPassBucketAcceptStatus_Undefined_Material;

  // outline pass: selected meshes, on flags alone
  if (layer == RendererLayer_Outline)
    return (cfg->flags & RendererMeshFlag_Selection) != 0
               ? RenderPassBucketAcceptStatus_Accepted
               : RenderPassBucketAcceptStatus_Outline;

  // a mesh on Layer_All goes to every pass
  if (cfg->layer != layer)
    return RenderPassBucketAcceptStatus_Unmatch_Layer;

  if (!bucket->any_pipeline &&
      render_pass_mesh_pipeline(mesh, mode) != bucket->pipeline)
    return RenderPassBucketAcceptStatus_Unmatch_Pipeline;

  return RenderPassBucketAcceptStatus_Accepted;
}

static const char *ACCEPT_LABEL[] __attribute__((unused)) = {
    [RenderPassBucketAcceptStatus_Accepted] = "ACCEPTED",
    [RenderPassBucketAcceptStatus_Hidden] = "Rejected (Hidden)",
    [RenderPassBucketAcceptStatus_Unmatch_DrawMode] = "Rejected (Draw Mode)",
    [RenderPassBucketAcceptStatus_Unmatch_Layer] = "Rejected (Layer)",
    [RenderPassBucketAcceptStatus_Unmatch_Pipeline] = "Rejected (Pipeline)",
    [RenderPassBucketAcceptStatus_Undefined_Material] = "Rejected (Material)",
    [RenderPassBucketAcceptStatus_Outline] = "Rejected (Outline)",
    [RenderPassBucketAcceptStatus_Unmatch_Flags] = "Rejected (Flags)",
};

/* ===================================================================== */
/* === BUCKET: add / remove / update / toggle ========================== */
/* ===================================================================== */

bool render_pass_bucket_add_mesh(RenderPassBucket *bucket, Mesh *mesh) {

  Instances *in = &bucket->instances;

  if (bucket->type == RenderPassBucketType_Material &&
      !bucket_mesh_material(bucket, mesh))
    return false;

  DrawBatch key;
  if (!bucket_batch_from_mesh(bucket, mesh, &key))
    return false;

  // batch: reuse the one with the same geometry + material, or open a new one
  uint32_t b = bucket_find_batch(bucket, &key);
  const bool new_batch = b == UINT32_MAX;

  if (new_batch) {
    if (bucket->draw_batch_list.count == FRUSTUM_BATCH_CAPACITY) {
      logger_add(LoggerFlag_Warning,
                 "Render pass bucket reached max batch capacity (%d)",
                 FRUSTUM_BATCH_CAPACITY);
      return false;
    }
    b = (uint32_t)bucket->draw_batch_list.count;
  }

  if (instances_insert_mesh(in, mesh, b,
                            bucket_mesh_material_id(bucket, mesh)) !=
      InstancesStatus_Success) {
    logger_add(LoggerFlag_Error, "Render pass bucket: instance insert failed.");
    return false;
  }

  if (new_batch) {
    key.count = 0;
    key.capacity = 0;
    STLI_INSERT(&bucket->draw_batch_list, &key);
    bucket->dirty |= RenderPassBucketDirty_Batches;
  }

  DrawBatch *batch = &bucket->draw_batch_list.entries[b];
  if (++batch->count > batch->capacity)
    bucket->dirty |= RenderPassBucketDirty_Batches; // region overflow

  if (in->count > bucket->gpu_capacity)
    bucket->dirty |= RenderPassBucketDirty_Capacity;

  return true;
}

bool render_pass_bucket_remove_mesh(RenderPassBucket *bucket, Mesh *mesh) {
  size_t slot;
  if (!instances_find_mesh(&bucket->instances, mesh, &slot))
    return false;
  bucket_remove_slot(bucket, slot);
  return true;
}

/*
  Re-evaluate a mesh this bucket already holds, after something about it
  changed (flags, geometry, material). Moving it needs nothing here: the
  mesh writes its own entry in the mesh pool.
  Meshes not in the bucket are left alone: adding is toggle_mesh's job.

    no longer accepted        -> remove
    geometry/material changed -> move to its new batch (remove + add)
    otherwise                 -> refresh its InstanceRef (material id)
*/
bool render_pass_bucket_refresh_mesh(RenderPassBucket *bucket, Mesh *mesh,
                                     RendererDrawMode mode,
                                     RendererLayer layer) {

  Instances *in = &bucket->instances;

  size_t slot;
  if (!instances_find_mesh(in, mesh, &slot))
    return false;

  if (render_pass_bucket_accepts(mesh, bucket, mode, layer) !=
      RenderPassBucketAcceptStatus_Accepted) {
    bucket_remove_slot(bucket, slot);
    return false;
  }

  DrawBatch key;
  if (!bucket_batch_from_mesh(bucket, mesh, &key)) {
    bucket_remove_slot(bucket, slot); // no drawable geometry anymore
    return false;
  }

  // buffers or material changed: it belongs to another (maybe new) batch
  if (bucket_find_batch(bucket, &key) != instances_batch(in, slot)) {
    bucket_remove_slot(bucket, slot);
    return render_pass_bucket_add_mesh(bucket, mesh);
  }

  instances_set_mesh_ref(in, slot, mesh, bucket_mesh_material_id(bucket, mesh));
  return true;
}

bool render_pass_bucket_toggle_mesh(RenderPassBucket *bucket, Mesh *mesh,
                                    RendererDrawMode mode, RendererLayer layer,
                                    bool remove_all) {

  const RenderPassBucketAcceptStatus accepted =
      render_pass_bucket_accepts(mesh, bucket, mode, layer);

  const bool wanted =
      !remove_all && accepted == RenderPassBucketAcceptStatus_Accepted;

  size_t slot;
  const bool present = instances_find_mesh(&bucket->instances, mesh, &slot);

  if (wanted && !present)
    return render_pass_bucket_add_mesh(bucket, mesh);

  if (!wanted && present)
    bucket_remove_slot(bucket, slot);

  return false;
}

/* ===================================================================== */
/* === BUCKET: draw functions (one per type) =========================== */
/* ===================================================================== */

static inline void bucket_draw_geometry(WGPURenderPassEncoder encoder,
                                        const DrawBatch *b, WGPUBuffer args,
                                        size_t k) {
  wgpuRenderPassEncoderSetVertexBuffer(encoder, 0, b->vertex_attribute, 0,
                                       WGPU_WHOLE_SIZE);
  wgpuRenderPassEncoderSetIndexBuffer(encoder, b->index_attribute,
                                      MESH_INDEX_FORMAT, 0, WGPU_WHOLE_SIZE);
  // instanceCount from the cull, firstInstance = batch region start
  wgpuRenderPassEncoderDrawIndexedIndirect(encoder, args,
                                           (uint64_t)k * FRUSTUM_ARGS_STRIDE);
}

/* pbr, textured, reflection: material per batch */
void render_pass_bucket_draw_material(WGPURenderPassEncoder encoder,
                                      const RenderPassBucket *bucket,
                                      WGPUBuffer draw_args,
                                      size_t batch_count) {

  for (size_t k = 0; k < batch_count; k++) {
    const DrawBatch *b = &bucket->draw_batch_list.entries[k];
    wgpuRenderPassEncoderSetBindGroup(
        encoder, RENDER_PASS_BUCKET_MATERIAL_GROUP_MATERIAL, *b->material, 0,
        NULL);
    bucket_draw_geometry(encoder, b, draw_args, k);
  }
}

/* shadow, depth prepass: geometry only */
void render_pass_bucket_draw_geometry(WGPURenderPassEncoder encoder,
                                      const RenderPassBucket *bucket,
                                      WGPUBuffer draw_args,
                                      size_t batch_count) {

  for (size_t k = 0; k < batch_count; k++)
    bucket_draw_geometry(encoder, &bucket->draw_batch_list.entries[k],
                         draw_args, k);
}
