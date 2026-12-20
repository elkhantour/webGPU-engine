#ifndef _PROBE_REFLECTION_CORE_H_
#define _PROBE_REFLECTION_CORE_H_

#include <stddef.h>
#include <stdint.h>

#include "backend/render_pass/render_pass.h"
#include "runtime/material/uniform.h"
#include "utils/dyli.h"
#include "webgpu/webgpu.h"

#define PROBE_REFLECTION_NEAR 0.1f
#define PROBE_REFLECTION_FAR 100.0f

typedef struct {
  const uint8_t max_views;
} ProbeReflectionListDebug;

typedef struct {
  void **entries;
  size_t *capacity;
  size_t *count;
  const size_t num;
  const size_t type_size;
  RenderPass *pass;
  const char *label;
} ProbeReflectionCreateList;


#endif
