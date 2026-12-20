#include "add.h"

#include <stdint.h>
#include <stdlib.h>

#include "internal.h"
#include "backend/logger.h"
#include "backend/reflection/draw.h"
#include "backend/renderer/renderer.h"
#include "backend/ubo.h"
#include "runtime/engine/engine.h"
#include "runtime/engine/ubo.h"
#include "runtime/helper/add.h"
#include "runtime/probe/reflection/grid.h"
#include "runtime/probe/reflection/plane.h"
#include "runtime/probe/reflection/probe.h"
#include "runtime/probe/reflection/reflection.h"
#include "runtime/probe/uniform.h"
#include "runtime/scene/add.h"
#include "runtime/scene/scene.h"

/*
  Probes: the scene creates the probe (CPU), the engine gives it its GPU side:
    1. an entry in the scene probe list uniform
    2. its view entries (cube faces / mirrored camera)
    3. upload of the probe list (count changed)
    4. its helper
*/

/* probe count changed: refresh the list uniform and upload it */
static void engine_upload_probe_list(Engine *engine, Scene *scene) {
  probe_list_update_uniform(&scene->probes);
  ubo_upload_entry(engine->ubo.environment, EnvironmentUBO_ProbeList,
                   &scene->probes.ubo_slot);
}

Helper *
engine_scene_add_probe_reflection_grid(Engine *engine,
                                       ProbeReflectionGridDescriptor *desc,
                                       ProbeReflectionGrid **dest) {

  Scene *scene = engine_get_active_scene(engine);

  ProbeReflectionGrid *grid = scene_add_probe_reflection_grid(scene, desc);
  if (grid == NULL)
    return NULL;

  if (dest)
    *dest = grid;

  // add each probe of the grid to the probe list ubo
  for (uint16_t i = 0; i < grid->probes.count; i++) {
    ProbeReflection *probe = grid->probes.entries[i];

    probe->ubo_uniform = probe_list_uniform_new_entry(
        scene->probes.ubo_slot.uniform, ProbeType_ReflectionProbe);
    probe_reflection_update_uniform(probe);

    // one view per cube face
    for (uint8_t v = 0; v < PROBE_REFLECTION_VIEW_COUNT; v++)
      probe->ubo_camera[v] = ubo_new_entry(engine->ubo.view, ViewUBO_View);

    probe_reflection_update_camera(probe);

    for (uint8_t v = 0; v < PROBE_REFLECTION_VIEW_COUNT; v++)
      ubo_upload_entry(engine->ubo.view, ViewUBO_View, &probe->ubo_camera[v]);
  }

  engine_upload_probe_list(engine, scene);

  const HelperAddDescriptor helper_desc = engine_helper_desc(engine, 0);
  Helper *helper = helper_manager_add_probe_reflection_grid(
      engine_get_helper_manager(engine), grid, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

Helper *
engine_scene_add_probe_reflection_plane(Engine *engine,
                                        ProbeReflectionPlaneDescriptor *desc,
                                        ProbeReflectionPlane **dest) {

  Scene *scene = engine_get_active_scene(engine);
  Renderer *renderer = engine_get_renderer(engine);

  // add draw callback if first probe
  if (scene->probes.reflection_plane.count == 0) {

    // TODO: FREE RESOURCE
    RendererDrawPlaneRelfectionData *data =
        calloc(1, sizeof(RendererDrawPlaneRelfectionData));

    if (data != NULL) {
      data->list = &scene->probes.reflection_plane;
      data->renderer = renderer;

      renderer_add_draw_callback(renderer, renderer_draw_plane_reflection,
                                 (void *)data, RendererDrawMode_Texture);
    } else {
      // never register the callback with NULL data: it would crash on draw
      logger_add(LoggerFlag_Error,
                 "Unable to allocate plane reflection draw data.");
    }
  }

  ProbeReflectionPlane *probe = scene_add_probe_reflection_plane(scene, desc);
  if (probe == NULL)
    return NULL;

  if (dest)
    *dest = probe;

  probe->ubo_uniform = probe_list_uniform_new_entry(
      scene->probes.ubo_slot.uniform, ProbeType_ReflectionPlane);
  probe_reflection_plane_update_uniform(probe);

  // mirrored camera view
  probe->ubo_camera = ubo_new_entry(engine->ubo.view, ViewUBO_View);
  probe_reflection_plane_update_camera(probe);
  ubo_upload_entry(engine->ubo.view, ViewUBO_View, &probe->ubo_camera);

  engine_upload_probe_list(engine, scene);

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, HELPER_TARGET_UNDEFINED);
  Helper *helper = helper_manager_add_probe_reflection_plane(
      engine_get_helper_manager(engine), probe, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}
