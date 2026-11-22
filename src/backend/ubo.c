#include "ubo.h"

#include <stdbool.h>
#include <stdint.h>

#include "backend/context.h"
#include "backend/logger.h"
#include "backend/registry.h"
#include "backend/resource_manager.h"
#include "runtime/camera/core.h"
#include "runtime/light/list.h"
#include "runtime/light/uniform.h"
#include "runtime/mesh/core.h"
#include "runtime/probe/core.h"
#include "runtime/probe/reflection/plane.h"
#include "runtime/probe/reflection/probe.h"
#include "runtime/scene/environment/core.h"
#include "runtime/shader/utils.h"
#include "runtime/viewport/core.h"
#include "utils/dyli.h"
#include "utils/projection.h"
#include "utils/stli.h"
#include "webgpu/webgpu.h"

static const struct {
  const size_t size;
  const size_t capacity;
  const char *label;
} ubo_type[UBO_TYPE_COUNT] = {
#define _(Name, Uniform, Capacity)                                             \
  [UBOType_##Name] = {                                                         \
      .size = sizeof(Uniform),                                                 \
      .capacity = Capacity,                                                    \
      .label = #Name,                                                          \
  },
    UBO_LIST(_)
#undef _
};

void ubo_init(UBOManager *manager) {

  logger_add(LoggerFlag_Process, "Initializing UBO Manager");

  manager->id = reg_register(manager, RegEntryType_Ubo);

  static const uint16_t ALIGNMENT = 16;
  static const uint16_t MIN_SIZE = 256;

  for (UBOType i = 0; i < UBO_TYPE_COUNT; i++) {

    if (ubo_type[i].size % ALIGNMENT != 0)
      logger_add(LoggerFlag_Warning,
                 "Attempting to set a UBO buffer (%d) not aligned with %hu "
                 "bytes (%lu). UBO Buffers require 256 alignment.",
                 i, ALIGNMENT, ubo_type[i].size);

    if (ubo_type[i].size < MIN_SIZE)
      logger_add(
          LoggerFlag_Warning,
          "Attempting to set a buffer (%d) not with a type size inferior to %hu"
          "bytes (%lu).",
          i, MIN_SIZE, ubo_type[i].size);

    UBOBuffer *buffer = &manager->buffers[i];

    FRLI_CREATE(&buffer->data, ubo_type[i].capacity, ubo_type[i].size,
                ubo_type[i].label);

    buffer->update_queue.capacity = UBO_UPDATE_QUEUE_CAPACITY;
    buffer->handle = rem_new_buffer(&(WGPUBufferDescriptor){
        .size = ubo_type[i].size * ubo_type[i].capacity,
        .mappedAtCreation = false,
        .usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Uniform,
        .label = ubo_type[i].label,
    });
  }
}

void ubo_destroy(UBOManager *manager) {}

UBOStatus ubo_update_entry(UBOManager *m, UBOType type, const UBOSlot *slot) {
  UBOBuffer *buffer = &m->buffers[type];
  switch (FRLI_UPDATE_AT(&buffer->data, slot->id, slot->uniform)) {
  case FreeListStatus_Success:
    return UBOStatus_Success;
  case FreeListStatus_OutOfBound:
    return UBOStatus_OutOfBound;
  default:
    return UBOStatus_UndefError;
  }
}

/**
   Transfer the slot data into the UBO buffer and update the slot id.
 */

UBOStatus ubo_insert_entry(UBOManager *m, UBOType type, UBOSlot *slot) {
  UBOBuffer *buffer = &m->buffers[type];
  size_t id;
  void *dst =
      FRLI_NEW_ENTRY(&buffer->data, &id); // claims a free slot, sets used/count
  if (!dst)
    return UBOStatus_OutOfBound;
  memcpy(dst, slot->uniform, buffer->data.type_size);
  slot->id = id;
  slot->uniform = dst;
  return ubo_upload_entry(m, type, slot);
}

UBOStatus ubo_upload_entry(UBOManager *manager, const UBOType type,
                           const UBOSlot *slot) {

  // update ubo buffer at index
  UBOBuffer *ubo = &manager->buffers[type];
  size_t offset = slot->id * ubo->data.type_size;

  rem_write_buffer(ubo->handle, offset, (uint8_t *)ubo->data.entries + offset,
                   ubo->data.type_size, REMWriteFlag_None);

  return UBOStatus_Success;
}

void ubo_upload(UBOManager *manager, const UBOType type) {

  UBOBuffer *ubo = &manager->buffers[type];
  rem_write_buffer(ubo->handle, 0, ubo->data.entries,
                   ubo->data.type_size * ubo->data.capacity, REMWriteFlag_None);
}

WGPUBuffer ubo_buffer_handle(UBOManager *manager, const UBOType type) {
  return manager->buffers[type].handle;
}

UBOSlot ubo_new_entry(UBOManager *manager, const UBOType type) {
  UBOBuffer *ubo = &manager->buffers[type];

  size_t id;
  void *new_entry = FRLI_NEW_ENTRY(&ubo->data, &id);

  return (UBOSlot){.uniform = new_entry, .id = id};
}

FreeListStatus ubo_remove_entry(UBOManager *manager, const UBOType type,
                                ubo_id_t index) {
  UBOBuffer *ubo = &manager->buffers[type];
  return FRLI_REMOVE_AT(&ubo->data, index);
}

size_t ubo_count(UBOManager *ubo, const UBOType type) {
  return ubo->buffers[type].data.count;
}

void *ubo_entry(UBOManager *ubo, const UBOType type, ubo_id_t index) {
  return (void *)((uint8_t *)ubo->buffers[type].data.entries +
                  index * ubo->buffers[type].data.type_size);
}

size_t ubo_find_index(UBOManager *manager, const UBOType type, void *data) {
  for (size_t i = 0; i < ubo_count(manager, type); i++)
    if (ubo_entry(manager, type, i) == data)
      return i;

  return UBO_INDEX_UNFOUND;
}

/**
   Insert and id of a specific Buffer type (view, mesh...) into the buffer
   update queue. Each queue is then read during the ubo_draw to write at the
   corresponding index.
   Using a queue prevent having "bool" last minutes flags.
 */
StaticListStatus ubo_update_queue_insert(UBOManager *manager,
                                         const UBOType type,
                                         const ubo_id_t id) {
  UBOBufferUpdateQueue *queue = &manager->buffers[type].update_queue;
  return STLI_INSERT(queue, (void *)&id);
}

StaticListStatus ubo_update_queue_shift(UBOManager *manager,
                                        const UBOType type) {
  UBOBufferUpdateQueue *queue = &manager->buffers[type].update_queue;
  return STLI_SHIFT(queue);
}

/*
   ▗▄▄▄ ▗▄▄▖  ▗▄▖ ▗▖ ▗▖
   ▐▌  █▐▌ ▐▌▐▌ ▐▌▐▌ ▐▌
   ▐▌  █▐▛▀▚▖▐▛▀▜▌▐▌ ▐▌
   ▐▙▄▄▀▐▌ ▐▌▐▌ ▐▌▐▙█▟▌
                       
 */

/* Single source of truth for the byte distance between two slots.
   If you move to dynamic offsets, return the 256-aligned stride here
   (and make the CPU array use the same one). */
static inline size_t buffer_stride(const UBOBuffer *ubo) {
  return ubo->data.type_size;
}

/* Byte offset of slot `id` from the start of the buffer. */
static inline size_t buffer_offset(const UBOBuffer *ubo, ubo_id_t id) {
  return (size_t)id * buffer_stride(ubo);
}

/* Byte size of the inclusive run [first, last]. */
static inline size_t buffer_run_size(const UBOBuffer *ubo, ubo_id_t first,
                                     ubo_id_t last) {
  return ((size_t)(last - first) + 1) * buffer_stride(ubo);
}

/* True if the slot exists and is currently in use. */
static inline int buffer_slot_valid(const UBOBuffer *ubo, ubo_id_t id) {
  return id < ubo->data.capacity && ubo->data.used[id];
}

static int ubo__cmp_id(const void *a, const void *b) {
  ubo_id_t x = *(const ubo_id_t *)a;
  ubo_id_t y = *(const ubo_id_t *)b;
  return (x > y) - (x < y);
}

typedef struct {
  size_t offset; // bytes from start of the GPU buffer
  size_t size;   // bytes to write
} UBORun;

/* Sort the update queue and drop duplicate ids, in place.
   Returns the new queue count (also stored in the queue). */
static size_t buffer_dedup(UBOBuffer *ubo) {
  UBOBufferUpdateQueue *q = &ubo->update_queue;
  if (q->count < 2)
    return q->count;

  qsort(q->entries, q->count, sizeof(ubo_id_t), ubo__cmp_id);

  size_t w = 1;
  for (size_t r = 1; r < q->count; r++)
    if (q->entries[r] != q->entries[w - 1])
      q->entries[w++] = q->entries[r];

  return q->count = w;
}

/* Turn the (sorted, unique) queue into contiguous byte runs.
   Skips freed or out-of-range slots. Returns the number of runs written
   to `out` (never more than out_cap). */
static size_t buffer_compact(const UBOBuffer *ubo, UBORun *out,
                                 size_t out_cap) {
  const UBOBufferUpdateQueue *q = &ubo->update_queue;
  size_t runs = 0;
  size_t i = 0;

  while (i < q->count && runs < out_cap) {
    ubo_id_t first = q->entries[i];
    if (!buffer_slot_valid(ubo, first)) {
      i++;
      continue;
    }

    ubo_id_t last = first;
    i++;
    while (i < q->count && q->entries[i] == last + 1 &&
           buffer_slot_valid(ubo, q->entries[i])) {
      last = q->entries[i++];
    }

    out[runs++] = (UBORun){
        .offset = buffer_offset(ubo, first),
        .size = buffer_run_size(ubo, first, last),
    };
  }

  return runs;
}


/*
 1. Fist we deduplicate ids in the queue
 2. We group 
 */
static void ubo_buffer_flush(UBOBuffer *ubo) {
  if (ubo->update_queue.count == 0)
    return;

  UBORun runs[UBO_UPDATE_QUEUE_CAPACITY]; // worst case: every id isolated

  buffer_dedup(ubo);
  size_t n = buffer_compact(ubo, runs, UBO_UPDATE_QUEUE_CAPACITY);

  for (size_t r = 0; r < n; r++)
    rem_write_buffer(ubo->handle, runs[r].offset,
                     (uint8_t *)ubo->data.entries + runs[r].offset, runs[r].size,
                     REMWriteFlag_None);

  ubo->update_queue.count = 0;
}

void ubo_draw_callback(void *data) {
  UBOManager *m = (UBOManager *)data;
  for (UBOType t = 0; t < UBO_TYPE_COUNT; t++)
    ubo_buffer_flush(&m->buffers[t]);
}
