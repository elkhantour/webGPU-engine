#ifndef _ENGINE_H_
#define _ENGINE_H_

#include "backend/job_system.h"
#include "backend/pipeline/render.h"
#include "backend/renderer/renderer.h"
#include "runtime/debug/debug.h"
#include "runtime/gizmo/gizmo.h"
#include "runtime/gui/gui.h"
#include "runtime/helper/helper.h"
#include "runtime/light/light.h"
#include "runtime/material/manager.h"
#include "runtime/mesh/mesh.h"
#include "runtime/scene/add.h"
#include "runtime/scene/scene.h"
#include "runtime/selection/selection.h"
#include "ubo.h"
#include <stdint.h>

/**
   The Engine implementation serves as a high level orchestration that
   automatically links up engine entities for systematized process (add, remove,
   move, update...).
   As a result instead of having:
   {
     scene_add_mesh();
     renderer_update_shadow_map();
     ubo_new_entry();
   }

   we would simply call engine_add_mesh();
 */
enum {
  ENGINE_SCENE_CAPACITY = 3,
};

typedef enum {
  EngineStatus_Success,
  EngineStatus_ReachMaxCapacity,
  EngineStatus_AllocFail,
  EngineStatus_UnfoundEntity,
  EngineStatus_InvalidPipeline,
  EngineStatus_RenderModeEqual,
  EngineStatus_UndefError,
} EngineStatus;

typedef struct {
  WGPUBindGroup views;
  WGPUBindGroup environments;
} EngineBindGroups;

struct Engine {

  Renderer *renderer;
  JobSystem *job_system;
  Gui *gui;
  EngineUBO ubo;
  EngineBindGroups bindgroups;
  MaterialManager material_manager;
  HelperManager helper_manager;
  DebugManager debug_manager;
  SelectionManager selection_manager;
  Gizmo gizmo;

  struct {
    Scene *entries[ENGINE_SCENE_CAPACITY];
    uint8_t count;
    uint8_t active;
  } scenes;
};

EngineStatus engine_init(Engine *);
EngineStatus engine_destroy(Engine *);

EngineStatus engine_set_active_scene(Engine *, Scene *);

static inline Scene *engine_active_scene(Engine *engine) {
  return engine->scenes.entries[engine->scenes.active];
}

static inline Renderer *engine_renderer(Engine *engine) {
  return engine->renderer;
}

static inline JobSystem *engine_job_system(Engine *engine) {
  return engine->job_system;
}

static inline Gui *engine_gui(Engine *engine) { return engine->gui; }

static inline EngineUBO *engine_ubo(Engine *engine) { return &engine->ubo; }

static inline MaterialManager *engine_material_manager(Engine *engine) {
  return &engine->material_manager;
}

static inline SelectionManager *engine_selection_manager(Engine *engine) {
  return &engine->selection_manager;
}

static inline HelperManager *engine_helper_manager(Engine *engine) {
  return &engine->helper_manager;
}

static inline DebugManager *engine_debug_manager(Engine *engine) {
  return &engine->debug_manager;
}

#endif
