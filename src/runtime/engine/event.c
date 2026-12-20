#include "event.h"

#include <emscripten/html5.h>
#include <stddef.h>

#include "backend/ubo.h"
#include "emscripten/em_types.h"
#include "runtime/camera/camera.h"
#include "runtime/camera/mode.h"
#include "runtime/engine/ubo.h"
#include "runtime/html_event/add.h"
#include "runtime/html_event/html_event.h"
#include "runtime/input/input.h"
#include "runtime/probe/reflection/plane.h"
#include "runtime/probe/reflection/reflection.h"
#include "runtime/scene/scene.h"

static bool engine_event_mouse(int, const EmscriptenMouseEvent *, void *);
static bool engine_event_wheel(int, const EmscriptenWheelEvent *, void *);
static bool engine_event_key(int, const EmscriptenKeyboardEvent *, void *);
static void engine_event_sync_view(Engine *);

void engine_event_register(Engine *engine) {

  // ASSUMED: owner is only used to remove the events later. They now belong
  // to the engine; swap for an engine-level owner id if you have one.
  const reg_id_t owner = engine_get_active_scene(engine)->id;

  html_event_add_mouse_move(&(HTMLEventMouse){
      .callback = engine_event_mouse,
      .data = engine,
      .size = 0,
      .owner = owner,
  });

  html_event_add_wheel(&(HTMLEventWheel){
      .callback = engine_event_wheel,
      .data = engine,
      .size = 0,
      .owner = owner,
  });

  html_event_add_key_down(&(HTMLEventKey){
      .callback = engine_event_key,
      .data = engine,
      .size = 0,
      .owner = owner,
  });
}

bool engine_event_mouse(int eventType, const EmscriptenMouseEvent *event,
                        void *data) {

  if (g_input.locked & InputLockState_Mouse)
    return EM_FALSE;

  engine_event_sync_view((Engine *)data);
  return EM_FALSE;
}

bool engine_event_wheel(int eventType, const EmscriptenWheelEvent *event,
                        void *data) {

  if (g_input.locked & InputLockState_Mouse)
    return EM_FALSE;

  engine_event_sync_view((Engine *)data);
  return EM_FALSE;
}

bool engine_event_key(int eventType, const EmscriptenKeyboardEvent *event,
                      void *data) {

  // keyboard lock (was the mouse lock)
  if (g_input.locked & InputLockState_Keyboard)
    return EM_FALSE;

  engine_event_sync_view((Engine *)data);
  return EM_FALSE;
}

/**
   The camera may have moved: update it and every view that depends on it,
   then queue their uploads (sent once, at the next UBO flush).
 */
void engine_event_sync_view(Engine *engine) {

  Scene *scene = engine_get_active_scene(engine);
  EngineUBO *ubo = &engine->ubo;

  // camera controls (orbit, fly...)
  Camera *camera = scene->active_camera;
  camera_mode_controller[camera->mode](camera);
  ubo_update_queue_insert(ubo->view, ViewUBO_View, scene->view.id);

  // planar reflections mirror the camera
  for (size_t i = 0; i < scene->probes.reflection_plane.count; i++) {
    ProbeReflectionPlane *probe = &scene->probes.reflection_plane.entries[i];

    probe_reflection_plane_update_camera(probe);
    probe_reflection_plane_update_uniform(probe);

    ubo_update_queue_insert(ubo->view, ViewUBO_View, probe->ubo_camera.id);
  }

  ubo_update_queue_insert(ubo->environment, EnvironmentUBO_ProbeList,
                          scene->probes.ubo_slot.id);
}
