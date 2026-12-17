#include "core.h"

#include <cglm/util.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "backend/logger.h"
#include "backend/mesh_config.h"
#include "backend/postfx/core.h"
#include "backend/registry.h"
#include "backend/resource_manager.h"
#include "backend/shaders/core.h"
#include "bucket.h"
#include "draw.h"
#include "runtime/mesh/core.h"
#include "runtime/mesh/ref_list.h"
#include "runtime/pipeline/render.h"
#include "runtime/shader/core.h"
#include "texture.h"
#include "utils/dyli.h"
#include "utils/stli.h"
#include "webgpu/webgpu.h"

static inline void init_color(RenderPass *, const RenderPassCreateDescriptor *);
static inline void init_depth(RenderPass *, const RenderPassCreateDescriptor *);

/* ===================================================================== */
/* === PASS ============================================================ */
/* ===================================================================== */

void render_pass_create(RenderPass *pass,
                        const RenderPassCreateDescriptor *desc) {

  // === assign core attributes ===
  pass->label = strdup(desc->label);
  pass->multisample = desc->multisample;
  pass->type = desc->type;

  // === assign draw callbacks ===
  pass->draw_callback = render_pass_im_draw;

  // === create render textures ===
  if (desc->color)
    init_color(pass, desc);

  if (desc->depth)
    init_depth(pass, desc);

  if (desc->draw_list)
    render_pass_draw_list_copy(desc->draw_list, &pass->buckets);
}

void render_pass_destroy(RenderPass *pass) {
  for (size_t i = 0; i < pass->buckets.count; i++)
    render_pass_bucket_destroy(&pass->buckets.entries[i]);
  pass->buckets.count = 0;

  free((void *)pass->label);
  pass->label = NULL;

  // TODO: color / depth textures and views, post fx
}

void render_pass_sync(RenderPass *pass) {
  for (size_t i = 0; i < pass->buckets.count; i++)
    render_pass_bucket_sync(&pass->buckets.entries[i]);
}

void render_pass_set_view(RenderPass *pass, const mat4 view_proj) {
  FrustumPlanes planes;
  frustum_planes_from_matrix(&planes, view_proj);
  for (size_t i = 0; i < pass->buckets.count; i++)
    render_pass_bucket_set_planes(&pass->buckets.entries[i], &planes);
}

/* Set (or replace) the pass-level bind group at group `index`, bound once
   per render pass for every bucket. `offsets` in binding order, NULL / 0
   when the group has no dynamic offset. Groups follow bind_layouts.h:

     uint32_t scene[] = {viewport_offset, camera_offset};
     render_pass_set_bindgroup(pass, SCENE_GROUP, scene_bg, scene, 2);
     render_pass_set_bindgroup(pass, ENVIRONMENT_GROUP, env_bg, NULL, 0);

     uint32_t light[] = {light_offset};                       // shadow pass
     render_pass_set_bindgroup(pass, SCENE_GROUP, light_bg, light, 1);
*/
void render_pass_set_bindgroup(RenderPass *pass, uint32_t bindgroup_index,
                               WGPUBindGroup handle, const uint32_t *offsets,
                               uint32_t offset_count) {

  if (offset_count > RENDER_PASS_MAX_DYNAMIC_OFFSETS) {
    logger_add(LoggerFlag_Warning,
               "Render pass '%s': %u dynamic offsets, max %d", pass->label,
               offset_count, RENDER_PASS_MAX_DYNAMIC_OFFSETS);
    offset_count = RENDER_PASS_MAX_DYNAMIC_OFFSETS;
  }
  if (!offsets)
    offset_count = 0;

  RenderPassBindGroupList *list = &pass->bindgroups;

  // replace the entry for this group if it exists...
  RenderPassBindGroup *entry = NULL;
  for (uint32_t i = 0; i < list->count; i++)
    if (list->entries[i].index == bindgroup_index)
      entry = &list->entries[i];

  // ...or append one
  if (!entry) {
    if (list->count == RENDER_PASS_MAX_BINDGROUPS) {
      logger_add(LoggerFlag_Warning,
                 "Render pass '%s': max pass bind groups reached (%d)",
                 pass->label, RENDER_PASS_MAX_BINDGROUPS);
      return;
    }
    entry = &list->entries[list->count++];
  }

  *entry = (RenderPassBindGroup){
      .handle = handle,
      .index = bindgroup_index,
      .offset_count = offset_count,
  };
  if (offset_count)
    memcpy(entry->offsets, offsets, offset_count * sizeof(uint32_t));
}

void render_pass_remove_bindgroup(RenderPass *pass, uint32_t index) {
  RenderPassBindGroupList *list = &pass->bindgroups;
  for (uint32_t i = 0; i < list->count; i++)
    if (list->entries[i].index == index) {
      list->entries[i] = list->entries[--list->count]; // keep it compact
      return;
    }
}

static inline void init_color(RenderPass *pass,
                              const RenderPassCreateDescriptor *desc) {

  // assign color attributes
  STLI_CREATE(&pass->color.views, sizeof(WGPUTextureView),
              "Render Pass Color Views");

  pass->color.texture = desc->color->texture;
  pass->color.attachment = desc->color->attachment;
  pass->color.views.count = 1;

  render_pass_texture_create_color(pass,
                                   &(RenderPassTextureDescriptor){
                                       .height = desc->height,
                                       .width = desc->width,
                                       .multisample = pass->multisample,
                                       .format = desc->color->format,
                                   },
                                   RenderPassTextureFlag_None);
}

static inline void init_depth(RenderPass *pass,
                              const RenderPassCreateDescriptor *desc) {

  STLI_CREATE(&pass->depth.views, sizeof(WGPUTextureView),
              "Render Pass Depth Views");

  pass->depth.texture = desc->depth->texture;
  pass->depth.attachment = desc->depth->attachment;
  pass->depth.views.count = 1;

  if (pass->depth.attachment.view == NULL)
    render_pass_texture_create_depth(pass,
                                     &(RenderPassTextureDescriptor){
                                         .height = desc->height,
                                         .width = desc->width,
                                         .multisample = desc->multisample,
                                         .format = desc->depth->format,
                                     },
                                     RenderPassTextureFlag_None);
}

/* ===================================================================== */
/* === PASS LIST ======================================================= */
/* ===================================================================== */

void render_pass_list_create(RenderPassList *list) { list->count = 0; }

RenderPass *
render_pass_list_insert_pass(RenderPassList *list,
                             const RenderPassCreateDescriptor *desc) {

  if (list->count == RENDER_PASS_MAX_DRAW_LIST) {
    logger_add(LoggerFlag_Warning,
               "Render pass list reached maxed capacity (%d)",
               RENDER_PASS_MAX_DRAW_LIST);
    return NULL;
  }

  RenderPass *new_pass = &list->layers[list->count++];
  render_pass_create(new_pass, desc);
  render_pass_list_update_child_passes_callback(list);
  return new_pass;
}

void render_pass_list_set_view(RenderPassList *list, const mat4 view_proj) {
  FrustumPlanes planes;
  frustum_planes_from_matrix(&planes, view_proj);
  for (size_t p = 0; p < list->count; p++) {
    RenderPass *pass = &list->layers[p];
    for (size_t i = 0; i < pass->buckets.count; i++)
      render_pass_bucket_set_planes(&pass->buckets.entries[i], &planes);
  }
}

/**
   Define automatically each last pass draw callback depending on the pass
   multisample.
 */
void render_pass_list_update_child_passes_callback(RenderPassList *list) {

  // reset previous pass callback to default
  for (size_t i = 0; i < list->count; i++)
    list->layers[i].draw_callback = render_pass_im_draw;

  // set last pass resolve
  {
    RenderPass *last_pass = &list->layers[list->count - 1];

    if (PipelineMultisampleCount_1x == last_pass->multisample)
      last_pass->draw_callback = render_pass_draw_callback_resolve_monosample;
    else if (PipelineMultisampleCount_4x == last_pass->multisample)
      last_pass->draw_callback = render_pass_draw_callback_resolve_multisample;
    else
      logger_add(
          LoggerFlag_Error,
          "Error while assigning render pass draw callback (pass: %s <%p>). No "
          "callback found "
          "for the Multisample %d, make sure the child render-pass has a valid "
          "multisample value.",
          last_pass->label, last_pass, last_pass->multisample);
  }
}

/* ===================================================================== */
/* === VIEWS =========================================================== */
/* ===================================================================== */

StaticListStatus render_pass_view_color_insert(RenderPass *pass,
                                               WGPUTextureView view) {
  return STLI_INSERT(&pass->color.views, (void *)&view);
}

StaticListStatus render_pass_view_depth_insert(RenderPass *pass,
                                               WGPUTextureView view) {
  return STLI_INSERT(&pass->depth.views, (void *)&view);
}

StaticListStatus render_pass_view_color_remove(RenderPass *pass,
                                               WGPUTextureView view) {
  return STLI_REMOVE(&pass->color.views, (void *)view);
}
StaticListStatus render_pass_view_depth_remove(RenderPass *pass,
                                               WGPUTextureView view) {
  return STLI_REMOVE(&pass->depth.views, (void *)view);
}

WGPUTextureView render_pass_view_color(RenderPass *pass, size_t index) {
  return pass->color.views.entries[index];
}
WGPUTextureView render_pass_view_depth(RenderPass *pass, size_t index) {
  return pass->depth.views.entries[index];
}
