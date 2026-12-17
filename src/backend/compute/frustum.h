#ifndef _COMPUTE_FRUSTUM_H_
#define _COMPUTE_FRUSTUM_H_

#include "utils/defines.h"
#include "webgpu/webgpu.h"
#include <cglm/cglm.h>
#include <stdint.h>

enum {
  FRUSTUM_WORKGROUP = 64,        // must match numthreads in frustum.slang
  FRUSTUM_BATCH_CAPACITY = 1024, // max draw batches (meshes) per pass
  FRUSTUM_PLANE_COUNT = 6,
  FRUSTUM_ARGS_STRIDE = 20, // bytes per DrawIndexedIndirect entry (5 x u32)
};

enum {
  // data: camera planes + instance count
  // updated when: camera moves
  FRUSTUM_BUFFER_UNIFORM = 0,

  // data: visible instance indices (all batches)
  // updated when: total region changes
  FRUSTUM_BUFFER_VISIBLE,

  // data: DrawIndexedIndirect args, one per batch
  // updated when: batch count changes
  FRUSTUM_BUFFER_DRAW_ARGS,

  // data: template copied into DRAW_ARGS every frame
  // updated when: batches changes (indexCount or firstInstance)
  FRUSTUM_BUFFER_ARGS_INIT,

  // data: start of each batch region in VISIBLE
  // updated when: batch changes
  FRUSTUM_BUFFER_BATCH_OFFSETS,

  FRUSTUM_BUFFER_COUNT,
};

typedef enum {
  FrustumStatus_Success,
  FrustumStatus_OutOfBound,
  FrustumStatus_InitFail,
  FrustumStatus_UndefError,
} FrustumStatus;

/* Six normalized planes. xyz = inward-facing normal, w = distance.
 * Order: left, right, bottom, top, near, far.
 * Works for anything that has a view-projection matrix: camera, spot light,
 * directional cascade (ortho), one face of a point light cube. */
typedef struct {
  vec4 planes[FRUSTUM_PLANE_COUNT];
} FrustumPlanes;

/* One indexed draw. Visible instances of this batch get a private region of
 * `max_instances` slots in the visible buffer. */
typedef struct {
  uint32_t index_count;
  uint32_t first_index;
  int32_t base_vertex;
  uint32_t max_instances;
} FrustumBatch;

typedef struct {
  FrustumPlanes frustum;
  uint32_t instance_count;
  uint32_t _pad[3];
} FrustumUniform; // 112 bytes

/*
  Inputs, both borrowed:
    meshes     MeshUniform[mesh_capacity]   engine mesh pool (world bounds)
    instances  InstanceRef[instance_capacity] the bucket's instances
  Thread i culls instances[i] with meshes[instances[i].mesh] bounds and writes
  i into its batch region of `visible`.
*/
typedef struct {
  const char *label;
  WGPUBuffer meshes;
  uint32_t mesh_capacity;
  WGPUBuffer instances;
  uint32_t instance_capacity;
  const FrustumBatch *batches;
  uint32_t batch_count;
} FrustumPassDescriptor;

typedef struct {
  const char *label;
  uint32_t instance_count, instance_capacity;
  uint32_t batch_count, visible_capacity;

  FrustumUniform uniform; // CPU copy
  WGPUBuffer meshes;      // borrowed
  uint32_t mesh_capacity;
  WGPUBuffer instances; // borrowed
  WGPUBuffer buffers[FRUSTUM_BUFFER_COUNT];
  WGPUBindGroup bindgroup;
} FrustumPass;

EXTERN_C_BEGIN

/* Extract planes from a column-major (cglm) view-projection matrix.
 * Assumes WebGPU clip space: z in [0, 1]. */
void frustum_planes_from_matrix(FrustumPlanes *out, const mat4 view_proj);

FrustumStatus compute_pass_frustum_create(FrustumPass *,
                                          const FrustumPassDescriptor *);

void compute_pass_frustum_destroy(FrustumPass *);

/* swap in a new instances buffer (e.g. after it was reallocated) */
FrustumStatus compute_pass_frustum_set_instances(FrustumPass *,
                                                 WGPUBuffer instances,
                                                 uint32_t instance_capacity);

FrustumStatus compute_pass_frustum_set_planes(FrustumPass *,
                                              const FrustumPlanes *);

FrustumStatus compute_pass_frustum_set_instance_count(FrustumPass *,
                                                      uint32_t count);

FrustumStatus compute_pass_frustum_draw(FrustumPass *); // builtin encoder

FrustumStatus compute_pass_frustum_draw_inline(FrustumPass *,
                                               const WGPUCommandEncoder);

/* Resources for the render pass */
static inline WGPUBuffer
compute_pass_frustum_draw_args(const FrustumPass *pass) {
  return pass->buffers[FRUSTUM_BUFFER_DRAW_ARGS];
}

static inline WGPUBuffer
compute_pass_frustum_visible_indices(const FrustumPass *pass) {
  return pass->buffers[FRUSTUM_BUFFER_VISIBLE];
}

EXTERN_C_END
#endif
