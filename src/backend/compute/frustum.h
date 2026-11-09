#ifndef _COMPUTE_FRUSTUM_H_
#define _COMPUTE_FRUSTUM_H_

#include "utils/defines.h"
#include "webgpu/webgpu.h"
#include <cglm/cglm.h>
#include <stdint.h>

/* enums instead of `static const` so they are valid array sizes in plain C */
enum {
  FRUSTUM_WORKGROUP = 64,      // must match numthreads in frustum.slang
  FRUSTUM_BATCH_CAPACITY = 64, // max draw batches (meshes) per pass
  FRUSTUM_PLANE_COUNT = 6,
  FRUSTUM_ARGS_STRIDE = 20, // bytes per DrawIndexedIndirect entry (5 x u32)
};

enum {
  FRUSTUM_BUFFER_UNIFORM = 0,
  FRUSTUM_BUFFER_VISIBLE,       // visible instance indices (all batches)
  FRUSTUM_BUFFER_DRAW_ARGS,     // DrawIndexedIndirect args, one per batch
  FRUSTUM_BUFFER_ARGS_INIT,     // template copied into DRAW_ARGS every frame
  FRUSTUM_BUFFER_BATCH_OFFSETS, // start of each batch region in VISIBLE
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

/* World-space AABB, 32 bytes. Matches `AABB` in frustum.slang. */
typedef struct {
  float center[3];
  uint32_t batch; // index into FrustumPassDescriptor.batches
  float extents[3]; // half-size
  uint32_t _pad;
} FrustumAABB;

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

typedef struct {
  const char *label;
  WGPUBuffer bounds; // FrustumAABB[instance_capacity], Storage. NOT owned.
  uint32_t instance_capacity;
  const FrustumBatch *batches;
  uint32_t batch_count;
} FrustumPassDescriptor;

typedef struct {
  const char *label;
  uint32_t instance_count, instance_capacity;
  uint32_t batch_count, visible_capacity;

  FrustumUniform uniform; // CPU copy
  WGPUBuffer bounds;      // borrowed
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

/* swap in a new bounds buffer (e.g. after it was reallocated) */
FrustumStatus compute_pass_frustum_set_bounds(FrustumPass *, WGPUBuffer bounds,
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
