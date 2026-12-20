#include "add.h"

#include <stdint.h>

#include "internal.h"
#include "backend/renderer/renderer.h"
#include "backend/shadow_map/draw.h"
#include "backend/shadow_map/shadow_map.h"
#include "backend/ubo.h"
#include "runtime/engine/engine.h"
#include "runtime/engine/ubo.h"
#include "runtime/helper/add.h"
#include "runtime/light/light.h"
#include "runtime/light/list.h"
#include "runtime/light/uniform.h"
#include "runtime/scene/add.h"
#include "runtime/scene/scene.h"
#include "utils/projection.h"

/*
  Lights: the scene creates the light (CPU), the engine gives it its GPU side:
    1. an entry in the scene light list uniform
    2. shadow: its view entries + shadow map registration and redraw
    3. upload of the light list (count changed)
    4. its helper
*/

/* light count changed: refresh the list uniform and upload it */
static void engine_upload_light_list(Engine *engine, Scene *scene) {
  light_list_uniform_update(&scene->lights);
  ubo_upload_entry(engine->ubo.environment, EnvironmentUBO_LightList,
                   &scene->lights.ubo_slot);
}

Helper *engine_scene_add_point_light(Engine *engine, PointLightDescriptor *desc,
                                     const LightCreateFlag flag,
                                     PointLight **dest) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  PointLight *light = scene_add_point_light(scene, desc);
  if (light == NULL)
    return NULL;

  if (dest)
    *dest = light;

  // light list entry
  light->ubo_uniform = light_list_uniform_new_entry(
      scene->lights.ubo_slot.uniform, LightType_Point);
  point_light_uniform_update(light);

  if (flag & LightCreateFlag_Shadow) {

    // one view per cube face
    for (uint8_t i = 0; i < PROJECTION_VIEW_COUNT; i++)
      light->ubo_projection[i] = ubo_new_entry(engine->ubo.view, ViewUBO_View);

    point_light_projection_update(light);

    for (uint8_t i = 0; i < PROJECTION_VIEW_COUNT; i++)
      ubo_upload_entry(engine->ubo.view, ViewUBO_View,
                       &light->ubo_projection[i]);

    ShadowMap *sm = &renderer->shadow_map;
    shadow_map_register_point_light(sm, light);

    // recompute shadow map if render mode
    if (renderer_draw_mode(renderer) == RendererDrawMode_Texture) {
      ShadowMapLight *light_group = &sm->lights[ShadowMapLightType_Point];
      const size_t index = light_group->caster.point.count - 1;
      shadow_map_draw_point_light(sm, index, NULL);
    }
  }

  engine_upload_light_list(engine, scene);

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, scene->lights.point.count - 1);
  Helper *helper = helper_manager_add_point_light(
      engine_get_helper_manager(engine), light, flag, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

Helper *engine_scene_add_spot_light(Engine *engine, SpotLightDescriptor *desc,
                                    const LightCreateFlag flag,
                                    SpotLight **dest) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  SpotLight *light = scene_add_spot_light(scene, desc);
  if (light == NULL)
    return NULL;

  if (dest)
    *dest = light;

  light->ubo_uniform = light_list_uniform_new_entry(
      scene->lights.ubo_slot.uniform, LightType_Spot);
  spot_light_uniform_update(light);

  if (flag & LightCreateFlag_Shadow) {

    light->ubo_projection = ubo_new_entry(engine->ubo.view, ViewUBO_View);
    spot_light_projection_update(light);
    ubo_upload_entry(engine->ubo.view, ViewUBO_View, &light->ubo_projection);

    ShadowMap *sm = &renderer->shadow_map;
    shadow_map_register_spot_light(sm, light);

    if (renderer_draw_mode(renderer) == RendererDrawMode_Texture) {
      ShadowMapLight *light_group = &sm->lights[ShadowMapLightType_Directional];
      const size_t index = light_group->caster.directional.spot.count - 1;
      shadow_map_draw_spot_light(sm, index, NULL);
    }
  }

  engine_upload_light_list(engine, scene);

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, scene->lights.spot.count - 1);
  Helper *helper = helper_manager_add_spot_light(
      engine_get_helper_manager(engine), light, flag, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

Helper *engine_scene_add_sun_light(Engine *engine, SunLightDescriptor *desc,
                                   const LightCreateFlag flag,
                                   SunLight **dest) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  SunLight *light = scene_add_sun_light(scene, desc);
  if (light == NULL)
    return NULL;

  if (dest)
    *dest = light;

  light->ubo_uniform = light_list_uniform_new_entry(
      scene->lights.ubo_slot.uniform, LightType_Sun);
  sun_light_uniform_update(light);

  if (flag & LightCreateFlag_Shadow) {

    light->ubo_projection = ubo_new_entry(engine->ubo.view, ViewUBO_View);
    sun_light_projection_update(light);
    ubo_upload_entry(engine->ubo.view, ViewUBO_View, &light->ubo_projection);

    ShadowMap *sm = &renderer->shadow_map;
    shadow_map_register_sun_light(sm, light);

    // recompute shadow map if render mode
    if (renderer_draw_mode(renderer) == RendererDrawMode_Texture) {
      ShadowMapLight *light_group = &sm->lights[ShadowMapLightType_Directional];
      const size_t index = light_group->caster.directional.sun.count - 1;
      shadow_map_draw_sun_light(sm, index, NULL);
    }
  }

  engine_upload_light_list(engine, scene);

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, scene->lights.sun.count - 1);
  Helper *helper = helper_manager_add_sun_light(
      engine_get_helper_manager(engine), light, flag, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

Helper *engine_scene_add_ambient_light(Engine *engine,
                                       AmbientLightDescriptor *desc,
                                       AmbientLight **dest) {

  Scene *scene = engine_get_active_scene(engine);

  AmbientLight *light = scene_add_ambient_light(scene, desc);
  if (light == NULL)
    return NULL;

  if (dest)
    *dest = light;

  light->ubo_uniform = light_list_uniform_new_entry(
      scene->lights.ubo_slot.uniform, LightType_Ambient);
  ambient_light_uniform_update(light);

  engine_upload_light_list(engine, scene);

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, scene->lights.ambient.count - 1);
  Helper *helper = helper_manager_add_ambient_light(
      engine_get_helper_manager(engine), light, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}
