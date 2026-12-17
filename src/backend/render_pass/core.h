#ifndef _RENDER_PASS_CORE_H_
#define _RENDER_PASS_CORE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <webgpu/webgpu.h>

#include "backend/mesh_config.h"
#include "backend/postfx/core.h"
#include "backend/registry.h"
#include "backend/shaders/core.h"
#include "runtime/mesh/core.h"
#include "runtime/mesh/mesh.h"
#include "runtime/pipeline/render.h"
#include "utils/dyli.h"
#include "utils/stli.h"

#include "bucket.h"

#define RENDER_PASS_VIEW_UNDEFINED 0
#define RENDER_PASS_VIEW_OVERRIDE_NONE 0

enum {
  RENDER_PASS_COUNT = 2,
  RENDER_PASS_VIEW_CAPACITY = 256,
};

typedef enum {
  RenderPassType_OnScreen,
  RenderPassType_OffScreen,
} RenderPassType;

typedef struct RenderPass RenderPass;
typedef struct RenderPassList RenderPassList;
typedef struct RenderPassDrawOptions RenderPassDrawOptions;

typedef void (*render_pass_draw_callback)(RenderPass *);
typedef void (*render_pass_list_draw_callback)(RenderPassList *);

typedef enum {
  RenderPassStatus_Success,
  RenderPassStatus_OutOfBoundDrawIndex,
  RenderPassStatus_BucketUnfound,
  RenderPassStatus_DrawListUpdateError,
  RenderPassStatus_MeshAlreadyEnabled,
  RenderPassStatus_AllocFail,
  RenderPassStatus_UndefError,
} RenderPassStatus;

// Descriptor
typedef struct {
  WGPUTexture texture;
  WGPUTexture resolve_texture;
  WGPUTextureView resolve_view;
  STATIC_LIST(WGPUTextureView, RENDER_PASS_VIEW_CAPACITY) views;
  WGPURenderPassColorAttachment attachment;
} RenderPassColor;

enum {
  RENDER_PASS_MAX_BINDGROUPS = 4,      // WebGPU default maxBindGroups
  RENDER_PASS_MAX_DYNAMIC_OFFSETS = 4, // per bind group
};

/* one bind group the pass binds for all its buckets (scene, environment...) */
typedef struct {
  WGPUBindGroup handle;
  uint32_t index; // group slot in the pipelines of this pass
  uint32_t offsets[RENDER_PASS_MAX_DYNAMIC_OFFSETS];
  uint32_t offset_count; // 0 = no dynamic offset
} RenderPassBindGroup;

/* compact: [0, count) are all set, no holes, no per-entry check at draw */
typedef struct {
  RenderPassBindGroup entries[RENDER_PASS_MAX_BINDGROUPS];
  uint32_t count;
} RenderPassBindGroupList;

typedef struct {
  WGPUTexture texture;
  STATIC_LIST(WGPUTextureView, RENDER_PASS_VIEW_CAPACITY) views;
  WGPURenderPassDepthStencilAttachment attachment;
} RenderPassDepth;

/**
   Basically a RenderPass is just a config with a color, depth attachment and a
   builtin encoder to render buckets from the render bucket.
*/
struct RenderPass {
  const char *label;
  RenderPassType type;
  RenderPassColor color;
  RenderPassDepth depth;
  RenderPipelineMultisampleCount multisample;

  RenderPassBucketList buckets;

  render_pass_draw_callback draw_callback;
  WGPUCommandEncoder command_encoder;

  // Pass-level bind groups (scene / view, environment...): bound once, right
  // after BeginRenderPass, and kept across every bucket's pipeline change.
  // Change one between draws (per light, per probe face) with
  // render_pass_set_bindgroup: no batch or bucket is touched.
  RenderPassBindGroupList bindgroups;

  PostFx post_fx;
};

struct RenderPassList {
  struct {

    struct {
      WGPUTexture texture;
      WGPUTextureView view;
    } color;

    struct {
      WGPUTexture texture;
      WGPUTextureView view;
    } depth;

  } shared;

  RenderPass layers[RENDER_PASS_MAX_DRAW_LIST];
  size_t count;
  render_pass_list_draw_callback draw_callback;
};

typedef struct {
  const int width;
  const int height;
  const RenderPipelineMultisampleCount multisample;
  const WGPUTextureFormat format;
} RenderPassTextureDescriptor;

typedef struct {
  WGPUTexture texture;
  WGPUTextureFormat format;
  WGPURenderPassDepthStencilAttachment attachment;
} RenderPassDepthAttachment;

typedef struct {
  WGPUTexture texture;
  WGPUTextureFormat format;
  WGPURenderPassColorAttachment attachment;
} RenderPassColorAttachment;

typedef struct {
  const RenderPassType type;
  const char *label;
  RenderPassColorAttachment *color;
  RenderPassDepthAttachment *depth;
  int width;
  int height;
  RenderPipelineMultisampleCount multisample;
  const RenderPassBucketListDescriptor *draw_list;
} RenderPassCreateDescriptor;

struct RenderPassDrawOptions {
  WGPUTextureView color, depth;
};

EXTERN_C_BEGIN

/* === Pass List === */
void render_pass_list_create(RenderPassList *);

RenderPass *render_pass_list_insert_pass(RenderPassList *,
                                         const RenderPassCreateDescriptor *);

void render_pass_list_update_child_passes_callback(RenderPassList *);

/* frustum planes from the camera, applied to every bucket of every pass */
void render_pass_list_set_view(RenderPassList *, const mat4 view_proj);

static inline RenderPass *render_pass_list_last_layer(RenderPassList *list) {
  return &list->layers[list->count - 1];
}

/* === Pass === */

void render_pass_create(RenderPass *, const RenderPassCreateDescriptor *);
void render_pass_destroy(RenderPass *);

/* push pending bucket changes to the GPU. Call before recording the frame
   (render_pass_list_draw does it for you). */
void render_pass_sync(RenderPass *);
void render_pass_set_view(RenderPass *, const mat4 view_proj);

void render_pass_set_bindgroup(RenderPass *, uint32_t index, WGPUBindGroup,
                               const uint32_t *offsets, uint32_t offset_count);
void render_pass_remove_bindgroup(RenderPass *, uint32_t index);

StaticListStatus render_pass_view_color_insert(RenderPass *, WGPUTextureView);
StaticListStatus render_pass_view_depth_insert(RenderPass *, WGPUTextureView);

StaticListStatus render_pass_view_color_remove(RenderPass *, WGPUTextureView);
StaticListStatus render_pass_view_depth_remove(RenderPass *, WGPUTextureView);

WGPUTextureView render_pass_view_color(RenderPass *, size_t);
WGPUTextureView render_pass_view_depth(RenderPass *, size_t);

EXTERN_C_END

#endif
