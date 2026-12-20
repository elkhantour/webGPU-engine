#include "frustum.h"
#include "backend/compute/compute.h"
#include "backend/context.h"
#include "backend/logger.h"
#include "backend/resource_manager.h"
#include "backend/instances.h"
#include "backend/shaders/shaders.h"
#include "runtime/mesh/ubo.h"
#include "webgpu/webgpu.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

static void compute_pass_frustum_cache_resources(FrustumPass *);

/* ---------------------------------------------------------------- planes -- */

void frustum_planes_from_matrix(FrustumPlanes *out, const mat4 m) {

  // cglm is column-major: row r, component i  ->  m[i][r]
  float p[FRUSTUM_PLANE_COUNT][4];

  for (int i = 0; i < 4; i++) {
    p[0][i] = m[i][3] + m[i][0]; // left
    p[1][i] = m[i][3] - m[i][0]; // right
    p[2][i] = m[i][3] + m[i][1]; // bottom
    p[3][i] = m[i][3] - m[i][1]; // top
    p[4][i] = m[i][2];           // near  (WebGPU: 0 <= z)
    p[5][i] = m[i][3] - m[i][2]; // far
  }

  for (int k = 0; k < FRUSTUM_PLANE_COUNT; k++) {
    float len =
        sqrtf(p[k][0] * p[k][0] + p[k][1] * p[k][1] + p[k][2] * p[k][2]);
    float inv = len > 0.0f ? 1.0f / len : 1.0f;
    out->planes[k][0] = p[k][0] * inv;
    out->planes[k][1] = p[k][1] * inv;
    out->planes[k][2] = p[k][2] * inv;
    out->planes[k][3] = p[k][3] * inv;
  }
}

/* ---------------------------------------------------------------- create -- */

FrustumStatus compute_pass_frustum_create(FrustumPass *pass,
                                          const FrustumPassDescriptor *desc) {

  if (!desc->meshes || !desc->instances || !desc->batches ||
      desc->batch_count == 0 ||
      desc->batch_count > FRUSTUM_BATCH_CAPACITY) {
    logger_add(
        LoggerFlag_Error,
        "Frustum pass '%s': invalid descriptor (batch count %u, max %u).",
        desc->label, desc->batch_count, (uint32_t)FRUSTUM_BATCH_CAPACITY);
    return FrustumStatus_OutOfBound;
  }

  memset(pass, 0, sizeof(*pass));
  pass->label = desc->label;
  pass->meshes = desc->meshes;
  pass->mesh_capacity = desc->mesh_capacity;
  pass->instances = desc->instances;
  pass->instance_capacity = desc->instance_capacity;
  pass->batch_count = desc->batch_count;

  // per-batch regions in the visible buffer + indirect args template
  uint32_t args[FRUSTUM_BATCH_CAPACITY * 5];
  uint32_t offsets[FRUSTUM_BATCH_CAPACITY];
  uint32_t cursor = 0;

  for (uint32_t i = 0; i < desc->batch_count; i++) {
    const FrustumBatch *b = &desc->batches[i];
    offsets[i] = cursor;

    args[i * 5 + 0] = b->index_count;
    args[i * 5 + 1] = 0; // instanceCount, filled by the compute shader
    args[i * 5 + 2] = b->first_index;
    args[i * 5 + 3] = (uint32_t)b->base_vertex;
    args[i * 5 + 4] = cursor; // firstInstance -> region start

    cursor += b->max_instances;
  }

  if (cursor == 0) {
    logger_add(LoggerFlag_Error, "Frustum pass '%s': no instances.",
               desc->label);
    return FrustumStatus_OutOfBound;
  }
  pass->visible_capacity = cursor;

  const uint64_t args_size = (uint64_t)desc->batch_count * FRUSTUM_ARGS_STRIDE;
  const uint64_t offsets_size = (uint64_t)desc->batch_count * sizeof(uint32_t);

  const struct {
    size_t index; // slot in pass->buffers
    const char *label;
    WGPUBufferUsage usage;
    uint64_t size;
    void *data;
  } buffers[] = {
      {
          FRUSTUM_BUFFER_UNIFORM,
          "Frustum Pass Uniform",
          WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst,
          sizeof(FrustumUniform),
          &pass->uniform,
      },

      {
          FRUSTUM_BUFFER_VISIBLE,
          "Frustum Pass Visible Indices",
          WGPUBufferUsage_Storage,
          (uint64_t)cursor * sizeof(uint32_t),
          NULL,
      },

      {
          FRUSTUM_BUFFER_DRAW_ARGS,
          "Frustum Pass Draw Args",
          WGPUBufferUsage_Storage | WGPUBufferUsage_Indirect |
              WGPUBufferUsage_CopyDst,
          args_size,
          NULL,
      },

      {
          FRUSTUM_BUFFER_ARGS_INIT,
          "Frustum Pass Draw Args Template",
          WGPUBufferUsage_CopySrc | WGPUBufferUsage_CopyDst,
          args_size,
          args,
      },

      {
          FRUSTUM_BUFFER_BATCH_OFFSETS,
          "Frustum Pass Batch Offsets",
          WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst,
          offsets_size,
          offsets,
      },
  };

  static const uint8_t BUFFER_COUNT = sizeof(buffers) / sizeof(buffers[0]);
  for (size_t i = 0; i < BUFFER_COUNT; i++) {
    pass->buffers[buffers[i].index] = rem_new_buffer(&(WGPUBufferDescriptor){
        .label = buffers[i].label,
        .usage = buffers[i].usage,
        .size = buffers[i].size,
    });

    if (buffers[i].data)
      rem_write_buffer(pass->buffers[buffers[i].index], 0, buffers[i].data,
                       buffers[i].size, REMWriteFlag_None);
  }

  compute_pass_frustum_cache_resources(pass);

  return FrustumStatus_Success;
}

void compute_pass_frustum_destroy(FrustumPass *pass) {

  for (uint8_t i = 0; i < FRUSTUM_BUFFER_COUNT; i++)
    rem_destroy_buffer(&pass->buffers[i]);

  if (pass->bindgroup) {
    wgpuBindGroupRelease(pass->bindgroup);
    pass->bindgroup = NULL;
  }
  // meshes / instances are borrowed, not destroyed here
}

/* ------------------------------------------------------------- resources -- */

static void compute_pass_frustum_cache_resources(FrustumPass *pass) {

  if (pass->bindgroup) {
    wgpuBindGroupRelease(pass->bindgroup);
    pass->bindgroup = NULL;
  }

  const ComputePipeline *compute_pipeline =
      std_compute_pipeline(ComputePipelineType_Frustum);

  const WGPUBindGroupLayout bind_group_layout =
      wgpuComputePipelineGetBindGroupLayout(compute_pipeline->handle, 0);

  WGPUBindGroupEntry entries[] = {
      {
          .binding = 0,
          .buffer = pass->buffers[FRUSTUM_BUFFER_UNIFORM],
          .size = sizeof(FrustumUniform),
      },
      {
          .binding = 1,
          .buffer = pass->meshes,
          .size = (uint64_t)pass->mesh_capacity * sizeof(MeshUniform),
      },
      {
          .binding = 2,
          .buffer = pass->instances,
          .size = (uint64_t)pass->instance_capacity * sizeof(InstanceRef),
      },
      {
          .binding = 3,
          .buffer = pass->buffers[FRUSTUM_BUFFER_VISIBLE],
          .size = (uint64_t)pass->visible_capacity * sizeof(uint32_t),
      },
      {
          .binding = 4,
          .buffer = pass->buffers[FRUSTUM_BUFFER_DRAW_ARGS],
          .size = (uint64_t)pass->batch_count * FRUSTUM_ARGS_STRIDE,
      },
      {
          .binding = 5,
          .buffer = pass->buffers[FRUSTUM_BUFFER_BATCH_OFFSETS],
          .size = (uint64_t)pass->batch_count * sizeof(uint32_t),
      },
  };

  static const int ENTRIES_COUNT = sizeof(entries) / sizeof(entries[0]);

  pass->bindgroup = wgpuDeviceCreateBindGroup(
      context_device(), &(WGPUBindGroupDescriptor){
                            .label = "Frustum Pass Bind Group",
                            .layout = bind_group_layout,
                            .entryCount = ENTRIES_COUNT,
                            .entries = entries,
                        });

  wgpuBindGroupLayoutRelease(bind_group_layout);
}

FrustumStatus compute_pass_frustum_set_instances(FrustumPass *pass,
                                                 WGPUBuffer instances,
                                                 uint32_t instance_capacity) {
  pass->instances = instances;
  pass->instance_capacity = instance_capacity;
  if (pass->instance_count > instance_capacity)
    pass->instance_count = instance_capacity;

  compute_pass_frustum_cache_resources(pass);
  return FrustumStatus_Success;
}

static inline void compute_pass_frustum_upload(FrustumPass *pass) {
  rem_write_buffer(pass->buffers[FRUSTUM_BUFFER_UNIFORM], 0, &pass->uniform,
                   sizeof(FrustumUniform), REMWriteFlag_None);
}

FrustumStatus compute_pass_frustum_set_planes(FrustumPass *pass,
                                              const FrustumPlanes *planes) {
  pass->uniform.frustum = *planes;
  compute_pass_frustum_upload(pass);
  return FrustumStatus_Success;
}

FrustumStatus compute_pass_frustum_set_instance_count(FrustumPass *pass,
                                                      uint32_t count) {
  if (count > pass->instance_capacity)
    return FrustumStatus_OutOfBound;

  pass->instance_count = count;
  pass->uniform.instance_count = count;
  compute_pass_frustum_upload(pass);
  return FrustumStatus_Success;
}

/* ------------------------------------------------------------------ draw -- */

FrustumStatus compute_pass_frustum_draw(FrustumPass *pass) {

  WGPUCommandEncoder command_encoder =
      wgpuDeviceCreateCommandEncoder(context_device(), NULL);

  compute_pass_frustum_draw_inline(pass, command_encoder);

  WGPUCommandBuffer compute_buffer =
      wgpuCommandEncoderFinish(command_encoder, NULL);

  wgpuQueueSubmit(context_queue(), 1, &compute_buffer);

  wgpuCommandEncoderRelease(command_encoder);
  wgpuCommandBufferRelease(compute_buffer);

  return FrustumStatus_Success;
}

FrustumStatus
compute_pass_frustum_draw_inline(FrustumPass *pass,
                                 const WGPUCommandEncoder command_encoder) {

  const ComputePipeline *compute_pipeline =
      std_compute_pipeline(ComputePipelineType_Frustum);

  // reset instanceCount of every batch (restore template)
  wgpuCommandEncoderCopyBufferToBuffer(
      command_encoder, pass->buffers[FRUSTUM_BUFFER_ARGS_INIT], 0,
      pass->buffers[FRUSTUM_BUFFER_DRAW_ARGS], 0,
      (uint64_t)pass->batch_count * FRUSTUM_ARGS_STRIDE);

  if (pass->instance_count == 0)
    return FrustumStatus_Success;

  /* === PASS  BEGIN === */
  WGPUComputePassEncoder compute_pass = wgpuCommandEncoderBeginComputePass(
      command_encoder,
      &(WGPUComputePassDescriptor){.label = "Frustum Compute Pass"});

  wgpuComputePassEncoderSetPipeline(compute_pass, compute_pipeline->handle);
  wgpuComputePassEncoderSetBindGroup(compute_pass, 0, pass->bindgroup, 0, NULL);

  // 1D dispatch: one thread per instance
  wgpuComputePassEncoderDispatchWorkgroups(
      compute_pass,
      (pass->instance_count + FRUSTUM_WORKGROUP - 1) / FRUSTUM_WORKGROUP, 1, 1);

  /* === PASS END === */
  wgpuComputePassEncoderEnd(compute_pass);
  wgpuComputePassEncoderRelease(compute_pass);

  return FrustumStatus_Success;
}
