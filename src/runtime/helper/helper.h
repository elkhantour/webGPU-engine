#ifndef _HELPER_H_
#define _HELPER_H_

#include "backend/registry.h"
#include "backend/renderer/renderer.h"
#include "runtime/camera/camera.h"
#include "runtime/engine/ubo.h"
#include "runtime/gizmo/gizmo.h"
#include "runtime/light/list.h"
#include "runtime/material/manager.h"
#include "runtime/mesh/mesh.h"
#include "runtime/probe/probe.h"
#include "runtime/viewport/viewport.h"
#include "utils/dyli.h"
#include "utils/name.h"

#define HELPER_TARGET_UNDEFINED UINT32_MAX
#define HELPER_ORIGIN_INDEX 0
#define HELPER_LIST_CAPACITY_DEFAULT 64

typedef enum { HelperStatus_Success, HelperStatus_UndefError } HelperStatus;

/*
  Materials shared by every helper. Created once in helper_manager_init and
  passed to the builders through HelperCreateDescriptor.materials.
*/
typedef enum {
  HelperMaterial_Wireframe_Black,
  HelperMaterial_Wireframe_Red,
  HelperMaterial_Wireframe_Blue,
  HelperMaterial_Wireframe_Green,
  HelperMaterial_Wireframe_Orange,   // camera
  HelperMaterial_Wireframe_Selected, // highlight (red, strong line)
  HelperMaterial_Icon,
  HelperMaterial_COUNT,
} HelperMaterial;

typedef struct HelperItem HelperItem;
typedef struct Helper Helper;

typedef struct {
  HelperItem *item;
  Engine *engine;
  float *offset;
} HelperItemTransformCallback;

typedef struct {
  HelperItem *item;
  Engine *engine;
  // HelperManager.materials: highlight swaps to the cached Selected material
  const Material *const *materials;
} HelperHighlightCallback;

typedef struct {
  HelperItem *item;
  EngineUBO *ubo;
  Renderer *renderer;
  LightList *light_list;
  ProbeList *probe_list;
  const float *value;
} HelperItemTransform;

typedef struct {
  Helper *helper;
  EngineUBO *ubo;
  Renderer *renderer;
  LightList *light_list;
  ProbeList *probe_list;
  const float *value;
} HelperTransform;

typedef void (*helper_transform_callback)(const HelperItemTransform *);
typedef void (*helper_transform_highlight_callback)(HelperHighlightCallback *);

/*
  One mesh of a helper, linked to the object it drives and to its callbacks.
*/
struct HelperItem {
  reg_id_t id;
  Mesh *mesh;
  // camera, light 'abstract' objects the meshes drives through transformation
  void *target;
  // index of object (ex in LightList or CameraList), not sure about this
  // flow...
  size_t target_list_index;
  // material restored on deselect (saved on select)
  const Material *base_material;
  helper_transform_callback transform_callback[GIZMO_MODE_COUNT];
  helper_transform_highlight_callback select_callback;
  helper_transform_highlight_callback deselect_callback;
};

/*
  The editor representation of one object (light, camera, probe...): one or
  more items. Since a helper may have multiple targets and meshes, the origin
  item defines its main position and target. The origin is always the first
  item (HELPER_ORIGIN_INDEX), set by helper_create.
*/
struct Helper {
  reg_id_t id;
  name_t name;
  DYNAMIC_LIST(HelperItem) items;
  HelperItem *origin;
};

typedef DYNAMIC_LIST(Helper) HelperList;

/*
  Standalone owner of every helper: the shared materials and the list of
  helpers. Knows nothing about the scene; whoever owns it (editor, engine)
  decides when helpers are created or removed.
*/
typedef struct {
  const Material *materials[HelperMaterial_COUNT];
  HelperList list;
  Mesh *grid; 
} HelperManager;

HelperStatus helper_manager_init(HelperManager *, MaterialManager *,
                                 WGPUTextureView icon_atlas);
// destroys every helper, the list and the shared materials
HelperStatus helper_manager_destroy(HelperManager *, MaterialManager *);

// new empty Helper slot, to pass to helper_<type>_create
Helper *helper_manager_new_helper(HelperManager *);
// destroys the helper's items and frees its slot
HelperStatus helper_manager_remove_helper(HelperManager *, Helper *);

typedef struct {
  size_t target_list_index; // the index of the object in it's parent list, so
                            // no need for lookup
  Camera *camera;
  Viewport *viewport;
  // HelperManager.materials, indexed by HelperMaterial
  const Material *const *materials;
} HelperCreateDescriptor;

#endif
