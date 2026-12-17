#ifndef _SCENE_CORE_H_
#define _SCENE_CORE_H_

#include <cglm/types.h>
#include <stddef.h>
#include <stdint.h>
#include <webgpu/webgpu.h>

#include "./debug/debug.h"
#include "./environment/environment.h"
#include "./layer.h"
#include "./selection/core.h"
#include "backend/clock.h"
#include "backend/postfx/core.h"
#include "backend/registry.h"
#include "backend/shaders/include/bloom.h"
#include "backend/shaders/include/composite.h"
#include "backend/stat.h"
#include "backend/ubo.h"
#include "debug/core.h"
#include "environment/core.h"
#include "event/core.h"
#include "runtime/camera/core.h"
#include "runtime/engine/ubo.h"
#include "runtime/gizmo/core.h"
#include "runtime/light/list.h"
#include "runtime/material/manager.h"
#include "runtime/mesh/core.h"
#include "runtime/mesh/list.h"
#include "runtime/probe/core.h"
#include "runtime/probe/reflection/grid.h"
#include "runtime/probe/reflection/plane.h"
#include "runtime/scene/editor_mesh/core.h"
#include "runtime/scene/mesh_cache.h"
#include "runtime/viewport/core.h"
#include "utils/vector/core.h"
#include "utils/vector/vec3_list.h"

enum {
  SCENE_MESH_LIST_DEFAULT_CAPACITY = 1024,
  SCENE_EDITOR_OBJECT_LIST_CAPACITY_DEFAULT = 128,
  SCENE_MESH_MAX_MESH_CAPACITY = 64,
  SCENE_MESH_CACHE_CAPACITY = 32,
  SCENE_CAMERA_LIST_CAPACITY = 16,
};

typedef uint8_t shader_bind_t;

typedef struct Scene Scene;

typedef enum {
  SceneStatus_Success,
  SceneStatus_MaxCapacityReach,
  SceneStatus_AllocFail,
  SceneStatus_MeshUnfound,
  SceneStatus_MeshAlreadyExists,
  SceneStatus_MeshInsertFail,
  SceneStatus_MeshAlreadyBuilt,
  SceneStatus_MeshHidden,
  SceneStatus_MeshVisible,
  SceneStatus_UnvalidPipeline,
  SceneStatus_UnregisterdPipeline,
  SceneStatuc_UndefError,
} SceneStatus;

struct Scene {

  reg_id_t id;

  // TODO not a big fan putting EngineUBO and MaterialManager in Scene, see why
  // necessary, and maybe move to a system or engine scope if possible
  EngineUBO *ubo;             // borrowed from the engine
  MaterialManager *materials; // borrowed from the engine
  const Material
      *icon_material; // editor icons (theme atlas), see scene_icon_material

  Camera *camera;
  Camera *active_camera;
  Viewport viewport;
  UBOSlot view; // main view: written by the active camera + viewport

  // Values lists
  LightList lights;
  CameraList cameras;
  ProbeList probes;
  MeshRefList meshes;
  SceneEditorMeshListArray editor_meshes;

  SceneMeshCache mesh_cache;

  SceneLayerSet layers; // meshes layer (for interaction logic)

  SceneEnvironment environment;

  // Debug related
  Gizmo gizmo;
  Mesh *grid; // TODO improve this...lol
  SceneDebug debug;
  SceneSelection selection;
  Statistics stats;
};

typedef struct {
  EngineUBO *ubo;
  MaterialManager *materials;
  const ViewportCreateDescriptor *viewport;
} SceneCreateDescriptor;

typedef void (*scene_draw_callback)(Scene *, WGPURenderPassEncoder *);
typedef void (*scene_build_callback)(Scene *);

void scene_init(Scene *, const SceneCreateDescriptor *);
void scene_destroy(Scene *);

// shared billboard material of the editor icons, created on first use
const Material *scene_icon_material(Scene *);

// scene layer quick access
MeshRefList *scene_layer_meshes(Scene *, const char *);

#endif
