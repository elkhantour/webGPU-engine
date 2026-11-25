#ifndef _STAT_H_
#define _STAT_H_

#include <webgpu/webgpu.h>
#include "utils/defines.h"

typedef enum {
  StatCount_Vertex,
  StatCount_Texture,
  StatCount_Shader,
  StatCount_DrawCall,
  StatCount_COUNT,
} StatCount;

typedef struct {
  int count[StatCount_COUNT];
} Statistics;

EXTERN_C_BEGIN

static inline void stat_init(Statistics *stat) { *stat = (Statistics){0}; }

static inline void stat_update_count(Statistics *stat, const StatCount type,
                                     int value) {
  stat->count[type] = value;
}

static inline int stat_get_count(Statistics *stat, const StatCount type) {
  return stat->count[type];
}

EXTERN_C_END

#endif
