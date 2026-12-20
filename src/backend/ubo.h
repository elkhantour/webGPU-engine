#ifndef _SHADER_UNIFORM_BUFFER_OBJECT_H_
#define _SHADER_UNIFORM_BUFFER_OBJECT_H_

#include <stdalign.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <webgpu/webgpu.h>

#include "backend/registry.h"
#include "utils/defines.h"
#include "utils/frli.h"
#include "utils/stli.h"

/**

   UBO

   A UBO owns a set of GPU buffers, one per entry of the list it is built
   from. Each buffer is a free list of fixed-size slots mirrored on the GPU,
   with an update queue flushed once per frame (contiguous runs only).

   It doesn't know what it stores: the list is given at init.

     MaterialManager  MATERIAL_LIST         Pbr, Wireframe, Glass, Grid
     EngineUBO        VIEW_UBO_LIST         View
     EngineUBO        ENVIRONMENT_UBO_LIST  LightList, ProbeList, Environment

   DEFINING A LIST

   An X-macro taking the entry macro `_` and a prefix `P`:

     #define VIEW_UBO_LIST(_, P)                                             \
         _(P, View, ViewUniform, 256, Uniform)

     UBO_DECLARE_TYPES(ViewUBO, VIEW_UBO_LIST)       // header
       -> enum { ViewUBO_View, ViewUBO_COUNT } ViewUBOType

     UBO_DEFINE_DESCRIPTORS(ViewUBO, VIEW_UBO_LIST)  // one .c file
       -> static const UBOBufferDescriptor ViewUBO_DESCRIPTORS[]

     ubo_init(ubo->view, &(UBODescriptor){
         .label = "View",
         .entries = ViewUBO_DESCRIPTORS,
         .count = ViewUBO_COUNT,
     });

   USAGE

   Uniform  ConstantBuffer<T> in Slang, bound per entry (dynamic offset or
            a fixed offset in the bind group). Slots are padded to 256 bytes
            (the offset alignment), whatever the struct size: bind slot `id`
            at ubo_offset(), size ubo_entry_size().
   Storage  StructuredBuffer<T> in Slang, the whole array is bound and the
            shader indexes it. Entry size only 16-aligned.

 */

enum {
  UBO_UPDATE_QUEUE_CAPACITY = 128,
};

#define UBO_INDEX_UNFOUND UINT32_MAX

typedef size_t ubo_id_t;

/* index into the list: any list's enum (ViewUBO_View, Material_Pbr...) */
typedef uint32_t ubo_type_t;

typedef enum {
  UBOStatus_Success,
  UBOStatus_OutOfBound,
  UBOStatus_UndefError,
} UBOStatus;

typedef enum {
  UBOUsage_Uniform,
  UBOUsage_Storage,
} UBOUsage;

/* One list entry: what one buffer of the manager stores. */
typedef struct {
  const char *label;
  size_t size;     // bytes per slot
  size_t capacity; // slots
  UBOUsage usage;
} UBOBufferDescriptor;

typedef struct {
  const char *label;
  const UBOBufferDescriptor *entries; // borrowed: must outlive the manager
  size_t count;
} UBODescriptor;

/* ==== LIST HelperS ==== */

#define UBO_ENUM_ENTRY(P, Name, Uniform, Capacity, Usage) P##_##Name,

#define UBO_DESCRIPTOR_ENTRY(P, Name, Uniform, Capacity, Usage)                \
  [P##_##Name] = {                                                             \
      .label = #P "." #Name,                                                   \
      .size = sizeof(Uniform),                                                 \
      .capacity = Capacity,                                                    \
      .usage = UBOUsage_##Usage,                                               \
  },

/* enum P_Name..., P_COUNT */
#define UBO_DECLARE_TYPES(P, LIST)                                             \
  typedef enum { LIST(UBO_ENUM_ENTRY, P) P##_COUNT } P##Type

/* static descriptor table P_DESCRIPTORS[P_COUNT] */
#define UBO_DEFINE_DESCRIPTORS(P, LIST)                                        \
  static const UBOBufferDescriptor P##_DESCRIPTORS[P##_COUNT] = {              \
      LIST(UBO_DESCRIPTOR_ENTRY, P)}

/* ==== MANAGER ==== */

typedef struct {
  ubo_id_t id;
  void *uniform;
} UBOSlot;

typedef STATIC_LIST(ubo_id_t, UBO_UPDATE_QUEUE_CAPACITY) UBOBufferUpdateQueue;

typedef struct {
  FREE_LIST(uint8_t) data; // slots of `stride` bytes (data.type_size)
  size_t entry_size;       // sizeof the stored struct (<= stride)
  UBOBufferUpdateQueue update_queue;
  bool overflow; // queue was full: the next flush uploads the whole buffer
  WGPUBuffer handle;
  UBOUsage usage;
} __attribute__((aligned(16))) UBOBuffer;

typedef struct {
  reg_id_t id;
  const char *label;
  UBOBuffer *buffers; // one per list entry, indexed by ubo_type_t
  size_t count;
} UBO;

EXTERN_C_BEGIN

void ubo_init(UBO *, const UBODescriptor *);
void ubo_destroy(UBO *);
void ubo_upload(UBO *, const ubo_type_t);

/* ==== GETTERS ==== */
WGPUBuffer ubo_buffer_handle(UBO *, const ubo_type_t);
UBOUsage ubo_usage(const UBO *, const ubo_type_t);
size_t ubo_buffer_size(const UBO *, const ubo_type_t); // whole list
size_t ubo_entry_size(const UBO *, const ubo_type_t);  // sizeof the struct
size_t ubo_stride(const UBO *, const ubo_type_t);      // bytes between slots

/* byte offset of a slot: what a bind group entry (or dynamic offset) uses */
static inline uint64_t ubo_offset(const UBO *m, const ubo_type_t type,
                                  ubo_id_t id) {
  return (uint64_t)id * ubo_stride(m, type);
}
size_t ubo_count(UBO *, const ubo_type_t);
size_t ubo_find_index(UBO *, const ubo_type_t, void *);
void *ubo_entry(UBO *, const ubo_type_t, ubo_id_t);

/* ==== SLOT MANAGEMENT ==== */
UBOStatus ubo_insert_entry(UBO *, const ubo_type_t, UBOSlot *);
UBOStatus ubo_update_entry(UBO *, const ubo_type_t, const UBOSlot *);
UBOStatus ubo_upload_entry(UBO *, const ubo_type_t, const UBOSlot *);
FreeListStatus ubo_remove_entry(UBO *, const ubo_type_t, ubo_id_t);
UBOSlot ubo_new_entry(UBO *, const ubo_type_t);

/* ==== SLOT ====*/
static inline void ubo_slot_set_uniform(UBOSlot *slot, const void *data,
                                        const size_t type_size) {
  memcpy(slot->uniform, data, type_size);
}

/* === BINDGROUP === */
WGPUBindGroup ubo_create_bindgroup(UBO *, ubo_type_t type,
                                   const WGPUBindGroupLayoutDescriptor *layout,
                                   uint32_t binding);

static inline ubo_id_t ubo_slot_id(const UBOSlot *slot) { return slot->id; }

/* ==== UPDATE QUEUE ==== */
StaticListStatus ubo_update_queue_insert(UBO *, const ubo_type_t,
                                         const ubo_id_t);
StaticListStatus ubo_update_queue_shift(UBO *, const ubo_type_t);

/* flush every buffer's update queue (draw callback, data = UBO *) */
void ubo_draw_callback(void *);

EXTERN_C_END

#endif
