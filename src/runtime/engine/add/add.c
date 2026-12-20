#include "add.h"

#include "internal.h"
#include "backend/logger.h"
#include "backend/mesh_config.h"
#include "backend/resource_manager.h"
#include "runtime/engine/engine.h"
#include "runtime/engine/material.h"
#include "runtime/helper/add.h"
#include "runtime/scene/add.h"
#include "runtime/scene/scene.h"

Scene *engine_add_scene(Engine *engine, const SceneCreateDescriptor *desc) {

  if (engine->scenes.count >= ENGINE_SCENE_CAPACITY) {
    logger_add(LoggerFlag_Error, "Engine reached max scene capacity (%lu)",
               (unsigned long)ENGINE_SCENE_CAPACITY);
    return NULL;
  }

  Scene *scene = rem_new_scene();

  if (!scene) {
    logger_add(LoggerFlag_Error,
               "Resource manager unable to provide a new scene.");
    return NULL;
  }

  scene_init(scene, desc);
  engine->scenes.entries[engine->scenes.count++] = scene;

  return scene;
}

// === Helpers ===

HelperAddDescriptor engine_helper_desc(Engine *engine, size_t target_index) {
  Scene *scene = engine_get_active_scene(engine);
  return (HelperAddDescriptor){
      .camera = scene->active_camera,
      .viewport = &scene->viewport,
      .target_list_index = target_index,
  };
}

/**
   Compared to casual meshes, helpers (lights/ camera) need to follow a more
   specific path when it comes to be added to the scene and especially how
   they are handled for selection.

   Helpers are segmented into:
   1. Items: one mesh each, the visual representation of the entity
   2. Target: the actual data (light, camera, probe)

   As a result, to add them we route their meshes like any other mesh, but
   register them in a different "branch" of the selection system
   (SelectionType_Helper), under the helper's id.
 */
void engine_add_helper(Engine *engine, Helper *helper) {

  if (helper == NULL)
    return;

  for (size_t i = 0; i < helper->items.count; i++) {
    Mesh *mesh = helper->items.entries[i].mesh;

    engine_scene_add_mesh_custom(engine, mesh, NULL,
                                 // default configuration for helper meshes
                                 &(RendererMeshConfigDescriptor){
                                     .flags = RendererMeshFlag_Fixed,
                                     .layer = RendererLayer_Default,
                                     .pipeline = engine_mesh_pipeline(mesh),
                                     .draw_mode = RendererDrawMode_All,
                                 },
                                 // Note that we do not add the mesh to ui
                                 // tree since we actually add the whole
                                 // helper id below. Same for the selection.
                                 EngineAddFlag_TreeHide |
                                     EngineAddFlag_Unselectable);

    selection_manager_register_mesh(engine_get_selection_manager(engine), mesh,
                                    helper->id, SelectionType_Helper);
  }

  // EDITORONLY
  if (engine->gui)
    gui_tree_insert(&engine->gui->tree, helper->id);
}

// === Camera ===

Helper *engine_scene_add_camera(Engine *engine,
                                const CameraCreateDescriptor *desc,
                                Camera **dest) {

  Scene *scene = engine_get_active_scene(engine);

  Camera *camera = scene_add_camera(scene, desc);
  if (camera == NULL)
    return NULL;

  if (dest)
    *dest = camera;

  const HelperAddDescriptor helper_desc =
      engine_helper_desc(engine, scene->cameras.count - 1);
  Helper *helper = helper_manager_add_camera(engine_get_helper_manager(engine),
                                             camera, &helper_desc);
  engine_add_helper(engine, helper);

  return helper;
}

// === Grid ===

Mesh *engine_add_grid(Engine *engine) {
  return helper_manager_add_grid(engine_get_helper_manager(engine),
                                 engine_get_material_manager(engine));
}
