#ifndef _BIND_SET_CORE_H_
#define _BIND_SET_CORE_H_

#include <stdbool.h>
#include <stdint.h>
#include <webgpu/webgpu.h>

#include "utils/defines.h"

/*
  BindSet: cached content of one bind group.

  Holds the resources of each binding (buffer range, texture view or sampler)
  and turns them into a WGPUBindGroup on demand. Setting a binding only marks
  the set dirty: the WGPUBindGroup is rebuilt once, the next time it's asked
  for (bind_set_handle), whatever the number of changes in between.

  It knows nothing about pipelines, meshes or materials: only a layout.
  Resources are borrowed, never released by the set.

    BindSet set;
    bind_set_init_from_layout(&set, &line_bind_group, "Wireframe");
    bind_set_buffer(&set, 0, buffer, offset, size);
    ...
    wgpuRenderPassEncoderSetBindGroup(pass, 2, bind_set_handle(&set), 0, NULL);
*/

enum {
  BIND_SET_MAX_ENTRIES = 16,
};

typedef struct {
  const char *label; // optional, shows up in WebGPU errors
  WGPUBindGroupLayout layout;
  WGPUBindGroupEntry entries[BIND_SET_MAX_ENTRIES];
  uint32_t count;
  WGPUBindGroup handle;
  bool dirty;
} BindSet;

EXTERN_C_BEGIN

/* Empty set for an existing layout (referenced, not owned) */
void bind_set_init(BindSet *, WGPUBindGroupLayout, const char *label);

/* Creates the layout from its descriptor and pre-fills every texture and
   sampler binding with a standard fallback (white texture, linear sampler...).
   Buffers are left empty: set them before the first bind_set_handle(). */
void bind_set_init_from_layout(BindSet *, const WGPUBindGroupLayoutDescriptor *,
                               const char *label);

void bind_set_destroy(BindSet *);

/* Raw WebGPU entries, set as is (binding taken from each entry). Same rules
   as the setters below, which are only shorthands for it. */
void bind_set_entries(BindSet *, const WGPUBindGroupEntry *, uint32_t count);

/* Setters: replace the binding if present, add it otherwise. No GPU work. */
void bind_set_buffer(BindSet *, uint32_t binding, WGPUBuffer, uint64_t offset,
                     uint64_t size);
void bind_set_texture(BindSet *, uint32_t binding, WGPUTextureView);
void bind_set_sampler(BindSet *, uint32_t binding, WGPUSampler);
void bind_set_remove(BindSet *, uint32_t binding);

/* Up-to-date WGPUBindGroup: rebuilt here if anything changed. NULL if a
   binding has no resource yet (logged). */
WGPUBindGroup bind_set_handle(BindSet *);

/* Force the rebuild now (e.g. at load time, to report errors early) */
bool bind_set_build(BindSet *);

static inline void bind_set_mark_dirty(BindSet *set) { set->dirty = true; }

EXTERN_C_END

#endif
