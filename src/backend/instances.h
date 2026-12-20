#ifndef _INSTANCES_H_
#define _INSTANCES_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "backend/registry.h"
#include "runtime/mesh/mesh.h"

#define INSTANCES_INDIRECT_ARGS_SIZE (5u * sizeof(uint32_t))
#define INSTANCE_INDEX_NONE UINT32_MAX

typedef enum {
  InstancesStatus_Success,
  InstancesStatus_AllocFail,
  InstancesStatus_Full,
  InstancesStatus_NotFound,
  InstancesStatus_UndefError
} InstancesStatus;

/*
  One draw of a mesh in a bucket. The mesh data itself (world, bounds, probe,
  plane) lives once in the engine mesh pool: `mesh` points at it. Uploaded as
  is to the bucket's `instances` buffer, and only changes on add / remove /
  refresh, never when the mesh moves.
  16 bytes, std430. Must match `InstanceRef` in Slang.
*/
typedef struct {
  uint32_t mesh;     // mesh pool slot (Mesh.ubo.id)
  uint32_t batch;    // draw batch in the bucket
  uint32_t material; // material pool slot (Material.id), 0 = legacy shader
  uint32_t _pad;
} InstanceRef;

_Static_assert(sizeof(InstanceRef) == 16, "InstanceRef must be 16 bytes");

typedef struct {
  InstanceRef *ref;  // -> GPU `instances` buffer (as is)
  reg_id_t *mesh_id; // CPU only: which mesh owns the slot
  size_t count;
  size_t capacity;

  // dirty slot range [dirty_min, dirty_max), empty when min >= max
  size_t dirty_min;
  size_t dirty_max;
} Instances;

EXTERN_C_BEGIN

InstancesStatus instances_init(Instances *, size_t capacity);
void instances_destroy(Instances *);
InstancesStatus instances_grow(Instances *, size_t new_capacity);

void instances_mark_dirty(Instances *, size_t slot);
void instances_clear_dirty(Instances *);

// Swap-remove. If another instance was moved into `slot`, its mesh id is
// written to *moved_mesh and *did_move is true. Both out params may be NULL.
InstancesStatus instances_remove_slot(Instances *, size_t slot,
                                      reg_id_t *moved_mesh, bool *did_move);

// mesh must be bound to the mesh pool (mesh_ubo_bind)
InstancesStatus instances_insert_mesh(Instances *, const Mesh *, uint32_t batch,
                                      uint32_t material);
InstancesStatus instances_remove_mesh(Instances *, const Mesh *);

// material or pool slot changed (refresh)
void instances_set_mesh_ref(Instances *, size_t slot, const Mesh *,
                            uint32_t material);

bool instances_find_mesh(const Instances *, const Mesh *, size_t *out_slot);

static inline uint32_t instances_batch(const Instances *in, size_t slot) {
  return in->ref[slot].batch;
}

EXTERN_C_END

#endif
