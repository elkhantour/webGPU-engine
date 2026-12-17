#include "bindset.h"

#include <string.h>

#include "backend/context.h"
#include "backend/logger.h"
#include "backend/std_resources/samplers.h"
#include "backend/std_resources/textures.h"

#ifndef BIND_SET_LAYOUT_ADDREF
#define BIND_SET_LAYOUT_ADDREF wgpuBindGroupLayoutReference
#endif

/* === entries ============================================================ */

static WGPUBindGroupEntry *find(BindSet *set, uint32_t binding) {
  for (uint32_t i = 0; i < set->count; i++)
    if (set->entries[i].binding == binding)
      return &set->entries[i];
  return NULL;
}

/* Write `entry` into its binding slot, mark dirty only if it changed */
static void put(BindSet *set, const WGPUBindGroupEntry *entry) {

  WGPUBindGroupEntry *slot = find(set, entry->binding);

  if (!slot) {
    if (set->count == BIND_SET_MAX_ENTRIES) {
      logger_add(LoggerFlag_Warning, "Bind set '%s': max entries (%d) reached.",
                 set->label ? set->label : "", BIND_SET_MAX_ENTRIES);
      return;
    }
    slot = &set->entries[set->count++];
  } else if (memcmp(slot, entry, sizeof(*entry)) == 0) {
    return; // same resource: nothing to rebuild
  }

  *slot = *entry;
  set->dirty = true;
}

/* === lifecycle ========================================================== */

void bind_set_init(BindSet *set, WGPUBindGroupLayout layout,
                   const char *label) {
  *set = (BindSet){.label = label, .layout = layout, .dirty = true};
  if (layout)
    BIND_SET_LAYOUT_ADDREF(layout);
}

/* standard placeholder for a texture binding of the layout */
static WGPUTextureView fallback_view(const WGPUTextureBindingLayout *t) {

  const bool depth = t->sampleType == WGPUTextureSampleType_Depth;

  switch (t->viewDimension) {
  case WGPUTextureViewDimension_2DArray:
    return std_texture_view(depth ? TextureViewType_Depth2DArray
                                  : TextureViewType_Float2DArray);
  case WGPUTextureViewDimension_Cube:
    return std_texture_view(TextureViewType_FloatCube);
  case WGPUTextureViewDimension_CubeArray:
    return std_texture_view(depth ? TextureViewType_DepthCubeArray
                                  : TextureViewType_FloatCubeArray);
  default: // 2D
    return std_texture_view(depth ? TextureViewType_Depth
                                  : TextureViewType_Float);
  }
}

static WGPUSampler fallback_sampler(const WGPUSamplerBindingLayout *s) {
  switch (s->type) {
  case WGPUSamplerBindingType_Comparison:
    return std_sampler(SamplerType_Depth);
  case WGPUSamplerBindingType_NonFiltering:
    return std_sampler(SamplerType_Nearest);
  default:
    return std_sampler(SamplerType_Linear);
  }
}

void bind_set_init_from_layout(BindSet *set,
                               const WGPUBindGroupLayoutDescriptor *desc,
                               const char *label) {

  WGPUBindGroupLayout layout =
      wgpuDeviceCreateBindGroupLayout(context_device(), desc);
  bind_set_init(set, layout, label);
  wgpuBindGroupLayoutRelease(layout); // the set holds its own reference

  for (size_t i = 0; i < desc->entryCount; i++) {
    const WGPUBindGroupLayoutEntry *e = &desc->entries[i];

    if (e->texture.sampleType != WGPUTextureSampleType_Undefined)
      bind_set_texture(set, e->binding, fallback_view(&e->texture));

    else if (e->sampler.type != WGPUSamplerBindingType_Undefined)
      bind_set_sampler(set, e->binding, fallback_sampler(&e->sampler));
  }
}

void bind_set_destroy(BindSet *set) {
  if (set->handle)
    wgpuBindGroupRelease(set->handle);
  if (set->layout)
    wgpuBindGroupLayoutRelease(set->layout);
  *set = (BindSet){0};
}

/* === setters ============================================================ */

void bind_set_entries(BindSet *set, const WGPUBindGroupEntry *entries,
                      uint32_t count) {
  for (uint32_t i = 0; i < count; i++)
    put(set, &entries[i]);
}

void bind_set_buffer(BindSet *set, uint32_t binding, WGPUBuffer buffer,
                     uint64_t offset, uint64_t size) {
  put(set, &(WGPUBindGroupEntry){
               .binding = binding,
               .buffer = buffer,
               .offset = offset,
               .size = size,
           });
}

void bind_set_texture(BindSet *set, uint32_t binding, WGPUTextureView view) {
  put(set, &(WGPUBindGroupEntry){.binding = binding, .textureView = view});
}

void bind_set_sampler(BindSet *set, uint32_t binding, WGPUSampler sampler) {
  put(set, &(WGPUBindGroupEntry){.binding = binding, .sampler = sampler});
}

void bind_set_remove(BindSet *set, uint32_t binding) {
  WGPUBindGroupEntry *slot = find(set, binding);
  if (!slot)
    return;
  *slot = set->entries[--set->count]; // order doesn't matter to WebGPU
  set->dirty = true;
}

/* === build ============================================================== */

bool bind_set_build(BindSet *set) {

  if (!set->layout) {
    logger_add(LoggerFlag_Error, "Bind set '%s': no layout.",
               set->label ? set->label : "");
    return false;
  }

  // one resource per entry, or WebGPU (and emscripten's asserts) rejects it
  for (uint32_t i = 0; i < set->count; i++) {
    const WGPUBindGroupEntry *e = &set->entries[i];
    if (!e->buffer && !e->textureView && !e->sampler) {
      logger_add(LoggerFlag_Error, "Bind set '%s': binding %u has no resource.",
                 set->label ? set->label : "", e->binding);
      set->dirty = false; // don't retry (and log) every frame: the next
                          // setter call marks it dirty again
      return false;
    }
  }

  if (set->handle)
    wgpuBindGroupRelease(set->handle);

  set->handle =
      wgpuDeviceCreateBindGroup(context_device(), &(WGPUBindGroupDescriptor){
                                                      .label = set->label,
                                                      .layout = set->layout,
                                                      .entryCount = set->count,
                                                      .entries = set->entries,
                                                  });

  set->dirty = false;
  return set->handle != NULL;
}

WGPUBindGroup bind_set_handle(BindSet *set) {
  if (set->dirty || !set->handle)
    bind_set_build(set);
  return set->handle;
}
