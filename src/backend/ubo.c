#include "ubo.h"

#include <stdbool.h>
#include <stdint.h>

#include "backend/context.h"
#include "backend/logger.h"
#include "backend/registry.h"
#include "backend/resource_manager.h"
#include "runtime/shader/utils.h"
#include "utils/dyli.h"
#include "utils/stli.h"
#include "webgpu/webgpu.h"

/* ===================================================================== */
/* === LIFECYCLE ======================================================= */
/* ===================================================================== */

void ubo_init(UBO *manager, const UBODescriptor *desc) {

  logger_add(LoggerFlag_Process, "Initializing UBO Manager '%s'",
             desc->label ? desc->label : "?");

  manager->id = reg_register(manager, RegEntryType_Ubo);
  manager->label = desc->label;
  manager->count = desc->count;
  manager->buffers = calloc(desc->count, sizeof(UBOBuffer));

  if (!manager->buffers) {
    logger_add(LoggerFlag_Error, "UBO Manager '%s': buffer alloc failed.",
               desc->label);
    manager->count = 0;
    return;
  }

  // Uniform: each slot is bound at its own offset, which WebGPU wants
  //          256-aligned -> slots padded to 256 (the struct keeps its size).
  // Storage: indexed array -> entries only need 16-byte alignment.
  static const uint16_t ALIGNMENT = 16;
  static const uint16_t OFFSET_ALIGNMENT = 256;

  for (ubo_type_t i = 0; i < desc->count; i++) {

    const UBOBufferDescriptor *d = &desc->entries[i];

    if (d->size % ALIGNMENT != 0)
      logger_add(LoggerFlag_Warning,
                 "UBO list '%s': entry size %lu is not %hu-byte aligned.",
                 d->label, d->size, ALIGNMENT);

    const size_t stride = d->usage == UBOUsage_Uniform
                              ? (d->size + OFFSET_ALIGNMENT - 1) /
                                    OFFSET_ALIGNMENT * OFFSET_ALIGNMENT
                              : d->size;

    UBOBuffer *buffer = &manager->buffers[i];
    buffer->usage = d->usage;
    buffer->entry_size = d->size;

    FRLI_CREATE(&buffer->data, d->capacity, stride, d->label);
    STLI_CREATE(&buffer->update_queue, sizeof(ubo_type_t), "UBO Update Queue");

    buffer->handle = rem_new_buffer(&(WGPUBufferDescriptor){
        .size = stride * d->capacity,
        .mappedAtCreation = false,
        .usage = WGPUBufferUsage_CopyDst |
                 (d->usage == UBOUsage_Storage ? WGPUBufferUsage_Storage
                                               : WGPUBufferUsage_Uniform),
        .label = d->label,
    });
  }
}

void ubo_destroy(UBO *manager) {
  for (size_t i = 0; i < manager->count; i++) {
    UBOBuffer *buffer = &manager->buffers[i];
    if (buffer->handle)
      rem_destroy_buffer(&buffer->handle);
    // TODO: free buffer->data (free list storage) with your FRLI destroy
  }

  free(manager->buffers);
  manager->buffers = NULL;
  manager->count = 0;
}

/* copies entry_size bytes (not the padded stride: the source is the struct) */
UBOStatus ubo_update_entry(UBO *m, ubo_type_t type, const UBOSlot *slot) {
  UBOBuffer *buffer = &m->buffers[type];
  if (slot->id >= buffer->data.capacity || !buffer->data.used[slot->id])
    return UBOStatus_OutOfBound;

  void *dst =
      (uint8_t *)buffer->data.entries + slot->id * buffer->data.type_size;
  if (dst != slot->uniform) // slot may already point at its own entry
    memcpy(dst, slot->uniform, buffer->entry_size);
  return UBOStatus_Success;
}

/**
   Transfer the slot data into the UBO buffer and update the slot id.
 */

UBOStatus ubo_insert_entry(UBO *m, ubo_type_t type, UBOSlot *slot) {
  UBOBuffer *buffer = &m->buffers[type];
  size_t id;
  void *dst =
      FRLI_NEW_ENTRY(&buffer->data, &id); // claims a free slot, sets used/count
  if (!dst)
    return UBOStatus_OutOfBound;
  memcpy(dst, slot->uniform, buffer->entry_size);
  slot->id = id;
  slot->uniform = dst;
  return ubo_upload_entry(m, type, slot);
}

UBOStatus ubo_upload_entry(UBO *manager, const ubo_type_t type,
                           const UBOSlot *slot) {

  // update ubo buffer at index
  UBOBuffer *ubo = &manager->buffers[type];
  size_t offset = slot->id * ubo->data.type_size;

  rem_write_buffer(ubo->handle, offset, (uint8_t *)ubo->data.entries + offset,
                   ubo->data.type_size, REMWriteFlag_None);

  return UBOStatus_Success;
}

void ubo_upload(UBO *manager, const ubo_type_t type) {

  UBOBuffer *ubo = &manager->buffers[type];
  rem_write_buffer(ubo->handle, 0, ubo->data.entries,
                   ubo->data.type_size * ubo->data.capacity, REMWriteFlag_None);
}

WGPUBuffer ubo_buffer_handle(UBO *manager, const ubo_type_t type) {
  return manager->buffers[type].handle;
}

UBOUsage ubo_usage(const UBO *manager, const ubo_type_t type) {
  return manager->buffers[type].usage;
}

size_t ubo_entry_size(const UBO *manager, const ubo_type_t type) {
  return manager->buffers[type].entry_size;
}

size_t ubo_stride(const UBO *manager, const ubo_type_t type) {
  return manager->buffers[type].data.type_size;
}

size_t ubo_buffer_size(const UBO *manager, const ubo_type_t type) {
  const UBOBuffer *b = &manager->buffers[type];
  return b->data.type_size * b->data.capacity;
}

UBOSlot ubo_new_entry(UBO *manager, const ubo_type_t type) {
  UBOBuffer *ubo = &manager->buffers[type];

  size_t id;
  void *new_entry = FRLI_NEW_ENTRY(&ubo->data, &id);

  return (UBOSlot){.uniform = new_entry, .id = id};
}

FreeListStatus ubo_remove_entry(UBO *manager, const ubo_type_t type,
                                ubo_id_t index) {
  UBOBuffer *ubo = &manager->buffers[type];
  return FRLI_REMOVE_AT(&ubo->data, index);
}

size_t ubo_count(UBO *ubo, const ubo_type_t type) {
  return ubo->buffers[type].data.count;
}

void *ubo_entry(UBO *ubo, const ubo_type_t type, ubo_id_t index) {
  return (void *)((uint8_t *)ubo->buffers[type].data.entries +
                  index * ubo->buffers[type].data.type_size);
}

size_t ubo_find_index(UBO *manager, const ubo_type_t type, void *data) {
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
StaticListStatus ubo_update_queue_insert(UBO *manager, const ubo_type_t type,
                                         const ubo_id_t id) {
  UBOBuffer *buffer = &manager->buffers[type];
  if (buffer->overflow)
    return StaticListStatus_Success;

  // full (e.g. many meshes moved this frame): fall back to a whole upload
  if (buffer->update_queue.count >= UBO_UPDATE_QUEUE_CAPACITY) {
    buffer->overflow = true;
    return StaticListStatus_Success;
  }

  return STLI_INSERT(&buffer->update_queue, (void *)&id);
}

StaticListStatus ubo_update_queue_shift(UBO *manager, const ubo_type_t type) {
  UBOBufferUpdateQueue *queue = &manager->buffers[type].update_queue;
  return STLI_SHIFT(queue);
}

WGPUBindGroup
ubo_create_bindgroup(UBO *m, ubo_type_t type,
                     const WGPUBindGroupLayoutDescriptor *layout_desc,
                     uint32_t binding) {

  WGPUBindGroupLayout layout =
      wgpuDeviceCreateBindGroupLayout(context_device(), layout_desc);

  WGPUBindGroup bindgroup = wgpuDeviceCreateBindGroup(
      context_device(), &(WGPUBindGroupDescriptor){
                            .label = m->buffers[type].data.label,
                            .layout = layout,
                            .entryCount = 1,
                            .entries =
                                &(WGPUBindGroupEntry){
                                    .binding = binding,
                                    .buffer = m->buffers[type].handle,
                                    .offset = 0,
                                    .size = m->buffers[type].entry_size,
                                },
                        });

  wgpuBindGroupLayoutRelease(layout);
  return bindgroup;
}

/*
   ▗▄▄▄ ▗▄▄▖  ▗▄▖ ▗▖ ▗▖
   ▐▌  █▐▌ ▐▌▐▌ ▐▌▐▌ ▐▌
   ▐▌  █▐▛▀▚▖▐▛▀▜▌▐▌ ▐▌
   ▐▙▄▄▀▐▌ ▐▌▐▌ ▐▌▐▙█▟▌

 */

/* Byte distance between two slots (256-padded for Uniform lists). */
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
  if (ubo->overflow) {
    rem_write_buffer(ubo->handle, 0, ubo->data.entries,
                     ubo->data.type_size * ubo->data.capacity,
                     REMWriteFlag_None);
    ubo->overflow = false;
    ubo->update_queue.count = 0;
    return;
  }

  if (ubo->update_queue.count == 0)
    return;

  UBORun runs[UBO_UPDATE_QUEUE_CAPACITY]; // worst case: every id isolated

  buffer_dedup(ubo);
  size_t n = buffer_compact(ubo, runs, UBO_UPDATE_QUEUE_CAPACITY);

  for (size_t r = 0; r < n; r++)
    rem_write_buffer(ubo->handle, runs[r].offset,
                     (uint8_t *)ubo->data.entries + runs[r].offset,
                     runs[r].size, REMWriteFlag_None);

  ubo->update_queue.count = 0;
}

void ubo_draw_callback(void *data) {
  UBO *m = (UBO *)data;
  for (size_t t = 0; t < m->count; t++)
    ubo_buffer_flush(&m->buffers[t]);
}
