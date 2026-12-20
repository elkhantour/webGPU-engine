#ifndef _ENGINE_ADD_H_
#define _ENGINE_ADD_H_

#include "backend/mesh_config.h"
#include "../engine.h"
#include "runtime/helper/helper.h"
#include "runtime/light/list.h"

typedef enum {
  EngineAddFlag_None = 0,
  EngineAddFlag_Hide = 1 << 0,
  EngineAddFlag_Unselectable = 1 << 1,
  EngineAddFlag_TreeHide = 1 << 2,
} EngineAddFlag;

enum {
  ENGINE_ADD_AUTO_BATCH = 0,
};

/*
  Adding objects to the active scene. The scene only creates the CPU object;
  the engine adds its GPU data (UBO entries, uploads, shadow maps), its helper
  and routes the helper meshes.

  The engine_scene_add_<object> functions return the Helper; the object goes to
  the last argument (optional). NULL if the object couldn't be created.

  Implementation, by concern:
    add.c    scene, camera, grid, helper routing
    light.c  lights (light list UBO, shadow maps)
    probe.c  reflection probes (probe list UBO, plane draw callback)
    mesh.c   meshes (build, route, shadow, selection, remove)
*/

Scene *engine_add_scene(Engine *, const SceneCreateDescriptor *);

// === Lights (light.c) ===
Helper *engine_scene_add_point_light(Engine *, PointLightDescriptor *,
                                     const LightCreateFlag, PointLight **);

Helper *engine_scene_add_spot_light(Engine *, SpotLightDescriptor *,
                                    const LightCreateFlag, SpotLight **);

Helper *engine_scene_add_sun_light(Engine *, SunLightDescriptor *,
                                   const LightCreateFlag, SunLight **);

Helper *engine_scene_add_ambient_light(Engine *, AmbientLightDescriptor *,
                                       AmbientLight **);

// === Probes (probe.c) ===
Helper *engine_scene_add_probe_reflection_grid(Engine *,
                                               ProbeReflectionGridDescriptor *,
                                               ProbeReflectionGrid **);

Helper *engine_scene_add_probe_reflection_plane(
    Engine *, ProbeReflectionPlaneDescriptor *, ProbeReflectionPlane **);

// === Camera (add.c) ===
Helper *engine_scene_add_camera(Engine *, const CameraCreateDescriptor *,
                                Camera **);

// === Grid (add.c) ===
// editor floor grid, owned by the engine's HelperManager
Mesh *engine_add_grid(Engine *);

// === Meshes (mesh.c) ===

// automatically assign the mesh within the default renderer batch based on its
// render pipeline type.
EngineStatus engine_scene_add_mesh(Engine *, Mesh *, const char *,
                                   const EngineAddFlag);

// manually enter the batch descriptor
EngineStatus engine_scene_add_mesh_custom(Engine *, Mesh *, const char *,
                                          const RendererMeshConfigDescriptor *,
                                          const EngineAddFlag);

EngineStatus engine_scene_remove_mesh(Engine *, Mesh *);
EngineStatus engine_scene_remove_mesh_ref_list(Engine *, MeshRefList *);

#endif
