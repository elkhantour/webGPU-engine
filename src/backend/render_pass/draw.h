#ifndef _RENDER_PASS_DRAW_H_
#define _RENDER_PASS_DRAW_H_

#include <stddef.h>
#include <string.h>

#include "backend/compute/frustum.h"
#include "backend/context.h"
#include "backend/postfx/core.h"
#include "backend/render_pass/core.h"
#include "backend/resource_manager.h"
#include "backend/shaders/core.h"
#include "core.h"
#include "runtime/mesh/core.h"
#include "runtime/mesh/shader/core.h"
#include "webgpu/webgpu.h"

/**

  ▗▄▄▄ ▗▄▄▖  ▗▄▖ ▗▖ ▗▖
  ▐▌  █▐▌ ▐▌▐▌ ▐▌▐▌ ▐▌
  ▐▌  █▐▛▀▚▖▐▛▀▜▌▐▌ ▐▌
  ▐▙▄▄▀▐▌ ▐▌▐▌ ▐▌▐▙█▟▌

   Used in hot path so we static inline the calls

 */

// Pass
static inline void render_pass_draw(RenderPass *);
static inline void render_pass_draw_callback_resolve_multisample(RenderPass *);
static inline void render_pass_draw_callback_resolve_monosample(RenderPass *);

// Pass Immediate mode functions
static inline WGPUCommandEncoder render_pass_im_begin(RenderPass *);
static inline void render_pass_im_draw(RenderPass *);
static inline void render_pass_im_end(RenderPass *);
static inline void render_pass_im_set_views(RenderPass *,
                                            const RenderPassDrawOptions *);
// Pass List
static inline void render_pass_list_draw(RenderPassList *);

/**
   ▗▄▄▖  ▗▄▖  ▗▄▄▖ ▗▄▄▖    ▗▖   ▗▄▄▄▖ ▗▄▄▖▗▄▄▄▖
   ▐▌ ▐▌▐▌ ▐▌▐▌   ▐▌       ▐▌     █  ▐▌     █
   ▐▛▀▘ ▐▛▀▜▌ ▝▀▚▖ ▝▀▚▖    ▐▌     █   ▝▀▚▖  █
   ▐▌   ▐▌ ▐▌▗▄▄▞▘▗▄▄▞▘    ▐▙▄▄▖▗▄█▄▖▗▄▄▞▘  █

   FRAME

     render_pass_list_set_view(list, view_proj)   <- caller, when camera moves
     render_pass_list_draw(list)
       ├─ sync every bucket (buffer resizes, frustum rebuilds, uploads)
       ├─ encoder
       │   for each pass:
       │     ├─ cull   : per bucket, frustum compute (copy reset + dispatch)
       │     └─ render : pass bind groups once (scene, environment...)
       │                 per bucket: pipeline + instances
       │                 per batch : (material) + DrawIndexedIndirect
       └─ submit

   For each multisample pass we render to the scene renderer shared color and
   depth textures (accumulate).
   And after all passes we make a final one (resolve pass) where we send the
   shared texture to the swapchain.

      Render Pass 1     Render Pass 2       Resolve Pass
      +-----------+     +-----------+      +-----------+
      |           |     |           |      |           |
      |  Texture  |  +  |  Texture  |  =>  | Swapchain |
      |           |     |           |      |           |
      +-----------+     +-----------+      +-----------+

  For monosample we directly render to the swapchain as it is 1x sampled

      Render Pass 1     Render Pass 2
      +-----------+     +-----------+
      |           |     |           |
      | Swapchain |  +  | Swapchain |
      |           |     |           |
      +-----------+     +-----------+

 */

void render_pass_list_draw(RenderPassList *list) {

  // GPU-side bucket changes first: buffers may be recreated here, so this must
  // happen before anything references them in the encoder.
  for (size_t i = 0; i < list->count; i++)
    render_pass_sync(&list->layers[i]);

  WGPUCommandEncoder command_encoder =
      wgpuDeviceCreateCommandEncoder(context_device(), NULL);

  // get swapchain view to be resolved
  WGPUTextureView swapchain_view =
      wgpuSwapChainGetCurrentTextureView(context_swapchain());

  // Go through and draw each mode render pass
  for (size_t i = 0; i < list->count; i++) {
    RenderPass *pass = &list->layers[i];
    pass->command_encoder = command_encoder;
    render_pass_draw(pass);
  }

  {
    // create command buffer
    WGPUCommandBuffer render_buffer =
        wgpuCommandEncoderFinish(command_encoder, NULL);
    wgpuQueueSubmit(context_queue(), 1, &render_buffer);

    // release command encoder
    wgpuCommandEncoderRelease(command_encoder);
    wgpuCommandBufferRelease(render_buffer);
    rem_destroy_view(&swapchain_view);
  }
}

/**
    ▗▄▄▖ ▗▄▖ ▗▖   ▗▖   ▗▄▄▖  ▗▄▖  ▗▄▄▖▗▖ ▗▖ ▗▄▄▖
   ▐▌   ▐▌ ▐▌▐▌   ▐▌   ▐▌ ▐▌▐▌ ▐▌▐▌   ▐▌▗▞▘▐▌
   ▐▌   ▐▛▀▜▌▐▌   ▐▌   ▐▛▀▚▖▐▛▀▜▌▐▌   ▐▛▚▖  ▝▀▚▖
   ▝▚▄▄▖▐▌ ▐▌▐▙▄▄▖▐▙▄▄▖▐▙▄▞▘▐▌ ▐▌▝▚▄▄▖▐▌ ▐▌▗▄▄▞▘

   Look up pass color draw based on msaa type

   MSAA Texture (Nx) ===> resolved ===> Swapchain texture (1x)
 */

/*
  Only for On Screen last render pass in a pass list
  Resolve msaa => revolve view => blit => swapchain
 */
void render_pass_draw_callback_resolve_multisample(RenderPass *pass) {
  // Transfert cached resolve view (sampled 1x) to pass resolve
  pass->color.attachment.resolveTarget = pass->color.resolve_view;
  render_pass_im_draw(pass);
  post_fx_draw(&pass->post_fx, pass->command_encoder);
}

/*
  Basically the same as the resolve_multisample, except we don't need to assign
  a resolve target since the view is already monosampled.
 */
void render_pass_draw_callback_resolve_monosample(RenderPass *pass) {
  render_pass_im_draw(pass);
  post_fx_draw(&pass->post_fx, pass->command_encoder);
}

void render_pass_draw(RenderPass *pass) { pass->draw_callback(pass); }

/*
   ▗▄▄▄▖▗▖  ▗▖▗▖  ▗▖▗▄▄▄▖▗▄▄▄ ▗▄▄▄▖ ▗▄▖▗▄▄▄▖▗▄▄▄▖
     █  ▐▛▚▞▜▌▐▛▚▞▜▌▐▌   ▐▌  █  █  ▐▌ ▐▌ █  ▐▌
     █  ▐▌  ▐▌▐▌  ▐▌▐▛▀▀▘▐▌  █  █  ▐▛▀▜▌ █  ▐▛▀▀▘
   ▗▄█▄▖▐▌  ▐▌▐▌  ▐▌▐▙▄▄▖▐▙▄▄▀▗▄█▄▖▐▌ ▐▌ █  ▐▙▄▄▖

  Immediate mode provide modular functions to build up the render pass drawing.
  If you drive a pass yourself (im_begin / im_draw / im_end), call
  render_pass_sync(pass) before im_begin.

 */

WGPUCommandEncoder render_pass_im_begin(RenderPass *pass) {
  pass->command_encoder =
      wgpuDeviceCreateCommandEncoder(context_device(), NULL);
  return pass->command_encoder;
}

void render_pass_im_set_views(RenderPass *pass,
                              const RenderPassDrawOptions *overrides) {
  if (overrides && overrides->color)
    pass->color.attachment.view = overrides->color;

  if (overrides && overrides->depth)
    pass->depth.attachment.view = overrides->depth;
}

void render_pass_im_end(RenderPass *pass) {

  // create command buffer
  WGPUCommandBuffer render_buffer = wgpuCommandEncoderFinish(
      pass->command_encoder, NULL); // after 'end render pass'

  // submit commands
  wgpuQueueSubmit(context_queue(), 1, &render_buffer);

  // release command encoder
  wgpuCommandEncoderRelease(pass->command_encoder);
  pass->command_encoder = NULL;

  wgpuCommandBufferRelease(render_buffer);
}

/*
  Same encoder, BEFORE the render pass begins.
  Each bucket: copy args template -> draw_args (instanceCount = 0), then one
  dispatch that culls bounds and fills visible + instanceCount.
 */
static inline void render_pass_cull(RenderPass *pass) {
  for (size_t j = 0; j < pass->buckets.count; j++) {
    RenderPassBucket *l = &pass->buckets.entries[j];
    if (l->frustrum.batch_count == 0)
      continue;
    compute_pass_frustum_draw_inline(&l->frustrum, pass->command_encoder);
  }
}

void render_pass_im_draw(RenderPass *pass) {

  render_pass_cull(pass); // must come first, outside the render pass

  const WGPURenderPassDescriptor pass_desc = {
      .label = pass->label,
      .colorAttachmentCount = 1,
      .colorAttachments = &pass->color.attachment,
      .depthStencilAttachment = &pass->depth.attachment,
  };

  WGPURenderPassEncoder pass_encoder =
      wgpuCommandEncoderBeginRenderPass(pass->command_encoder, &pass_desc);

  // once per render pass: scene / environment groups, kept bound across
  // every bucket's pipeline change

  for (uint32_t i = 0; i < pass->bindgroups.count; i++) {
    const RenderPassBindGroup *g = &pass->bindgroups.entries[i];
    wgpuRenderPassEncoderSetBindGroup(pass_encoder, g->index, g->handle,
                                      g->offset_count, g->offsets);
  }

  for (size_t j = 0; j < pass->buckets.count; j++) {
    RenderPassBucket *bucket = &pass->buckets.entries[j];

    // empty or unsynced bucket: nothing to draw
    if (bucket->frustrum.batch_count == 0 || !bucket->instance_bindgroup)
      continue;

    WGPURenderPipeline pipeline =
        (*std_render_pipeline(bucket->pipeline))->handle;
    wgpuRenderPassEncoderSetPipeline(pass_encoder, pipeline);

    // once per bucket: meshes + visible + instances (group 1)
    wgpuRenderPassEncoderSetBindGroup(pass_encoder,
                                      RENDER_PASS_BUCKET_GROUP_INSTANCE,
                                      bucket->instance_bindgroup, 0, NULL);

    // frustum batch count == batch list count after sync; min() guards an
    // unsynced bucket from indexing past draw_args
    const size_t batch_count =
        bucket->draw_batch_list.count < bucket->frustrum.batch_count
            ? bucket->draw_batch_list.count
            : bucket->frustrum.batch_count;

    // batches, the way this bucket's type draws
    bucket->draw(pass_encoder, bucket,
                 compute_pass_frustum_draw_args(&bucket->frustrum),
                 batch_count);
  }

  wgpuRenderPassEncoderEnd(pass_encoder);
  wgpuRenderPassEncoderRelease(pass_encoder);
}

#endif
