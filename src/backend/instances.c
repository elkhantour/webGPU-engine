#include "backend/instances.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "backend/logger.h"

// Every SoA array: address of the pointer + element size.
typedef struct {
  void **entries;
  size_t type_size;
} InstancesArray;

#define INSTANCES_ARRAYS(in)                                                   \
  {                                                                            \
    {(void **)&(in)->ref, sizeof(*(in)->ref)},                                 \
        {(void **)&(in)->mesh_id, sizeof(*(in)->mesh_id)},                     \
  }

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

void instances_mark_dirty(Instances *in, size_t slot) {
  if (in->dirty_min >= in->dirty_max) {
    in->dirty_min = slot;
    in->dirty_max = slot + 1;
    return;
  }
  if (slot < in->dirty_min)
    in->dirty_min = slot;
  if (slot + 1 > in->dirty_max)
    in->dirty_max = slot + 1;
}

void instances_clear_dirty(Instances *in) { in->dirty_min = in->dirty_max = 0; }

InstancesStatus instances_init(Instances *instances, const size_t capacity) {
  if (!instances || capacity == 0)
    return InstancesStatus_UndefError;

  memset(instances, 0, sizeof(*instances));

  InstancesArray lists[] = INSTANCES_ARRAYS(instances);

  for (size_t i = 0; i < ARRAY_LEN(lists); i++) {
    *lists[i].entries = calloc(capacity, lists[i].type_size);
    if (*lists[i].entries == NULL) {
      instances_destroy(instances);
      return InstancesStatus_AllocFail;
    }
  }

  instances->capacity = capacity;
  return InstancesStatus_Success;
}

void instances_destroy(Instances *instances) {
  if (!instances)
    return;

  InstancesArray lists[] = INSTANCES_ARRAYS(instances);

  for (size_t i = 0; i < ARRAY_LEN(lists); i++)
    free(*lists[i].entries);

  memset(instances, 0, sizeof(*instances));
}

InstancesStatus instances_grow(Instances *instances, size_t new_capacity) {
  if (new_capacity <= instances->capacity)
    return InstancesStatus_Success;

  InstancesArray lists[] = INSTANCES_ARRAYS(instances);
  void *fresh[ARRAY_LEN(lists)];

  // on failure, commit what moved so the struct stays valid
  for (size_t i = 0; i < ARRAY_LEN(lists); i++) {
    fresh[i] = realloc(*lists[i].entries, new_capacity * lists[i].type_size);
    if (!fresh[i]) {
      for (size_t j = 0; j < i; j++)
        *lists[j].entries = fresh[j];
      return InstancesStatus_AllocFail;
    }
  }
  for (size_t i = 0; i < ARRAY_LEN(lists); i++)
    *lists[i].entries = fresh[i];

  instances->capacity = new_capacity;
  return InstancesStatus_Success;
}

static InstanceRef mesh_ref(const Mesh *mesh, uint32_t batch,
                            uint32_t material) {
  return (InstanceRef){
      .mesh = (uint32_t)mesh->ubo.id,
      .batch = batch,
      .material = material,
  };
}

InstancesStatus instances_insert_mesh(Instances *in, const Mesh *mesh,
                                      uint32_t batch, uint32_t material) {

  if (!mesh->ubo.uniform) {
    logger_add(LoggerFlag_Error,
               "Instances: mesh '%s' has no mesh pool entry (mesh_ubo_bind).",
               mesh->name);
    return InstancesStatus_UndefError;
  }

  if (in->count >= in->capacity) {
    InstancesStatus s =
        instances_grow(in, in->capacity ? in->capacity * 2 : 32);
    if (s != InstancesStatus_Success)
      return s;
  }

  const size_t slot = in->count++;
  in->ref[slot] = mesh_ref(mesh, batch, material);
  in->mesh_id[slot] = mesh->id;

  instances_mark_dirty(in, slot);
  return InstancesStatus_Success;
}

InstancesStatus instances_remove_slot(Instances *in, size_t slot,
                                      reg_id_t *moved_mesh, bool *did_move) {
  if (slot >= in->count)
    return InstancesStatus_NotFound;

  const size_t last = in->count - 1;
  bool moved = false;

  if (slot != last) {
    in->ref[slot] = in->ref[last];
    in->mesh_id[slot] = in->mesh_id[last];

    if (moved_mesh)
      *moved_mesh = in->mesh_id[slot];
    instances_mark_dirty(in, slot);
    moved = true;
  }
  in->count--;

  if (did_move)
    *did_move = moved;
  return InstancesStatus_Success;
}

void instances_set_mesh_ref(Instances *in, size_t slot, const Mesh *mesh,
                            uint32_t material) {
  assert(slot < in->count);
  const InstanceRef ref = mesh_ref(mesh, in->ref[slot].batch, material);
  if (memcmp(&ref, &in->ref[slot], sizeof(ref)) == 0)
    return;
  in->ref[slot] = ref;
  instances_mark_dirty(in, slot);
}

bool instances_find_mesh(const Instances *in, const Mesh *mesh,
                         size_t *out_slot) {
  // O(n): only on add / remove / refresh now, never per frame
  for (size_t slot = 0; slot < in->count; slot++) {
    if (in->mesh_id[slot] == mesh->id) {
      if (out_slot)
        *out_slot = slot;
      return true;
    }
  }
  return false;
}

InstancesStatus instances_remove_mesh(Instances *in, const Mesh *mesh) {
  size_t slot;
  if (!instances_find_mesh(in, mesh, &slot))
    return InstancesStatus_NotFound;
  return instances_remove_slot(in, slot, NULL, NULL);
}
