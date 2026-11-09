#ifndef _SCENE_LAYER_
#define _SCENE_LAYER_

#include <stddef.h>

#include "runtime/mesh/mesh.h"
#include "runtime/mesh/core.h"
#include "utils/dyli.h"
#include "runtime/mesh/core.h"

#define SCENE_LAYER_CAPACITY 16
#define SCENE_LAYER_SET_CAPACITY 128
#define SCENE_STD_LAYER_COUNT 4

typedef enum {
  SceneLayerStatus_Success,
  SceneLayerStatus_AllocFail,
  SceneLayerStatus_SetUnfound,
  SceneLayerStatus_UnderError,
} SceneLayerStatus;

static const char *const SCENE_LAYER_DEFAULT = "Default";
static const char *const SCENE_LAYER_GIZMO = "Gizmo";
static const char *const SCENE_LAYER_GIZMO_SELECTABLE = "Gizmo Selectable";
static const char *const SCENE_LAYER_UNSELECTABLE = "Unselectable";

typedef struct {
  char *name;
  MeshRefList meshes;
} SceneLayer;

typedef DYNAMIC_LIST(SceneLayer) SceneLayerSet;

void scene_layer_init(SceneLayerSet *);

/*Layer*/
SceneLayerStatus scene_layer_create(SceneLayer *, const char *, size_t);
void scene_layer_empty(SceneLayer *);
void scene_layer_rename(SceneLayer *, const char *);
void scene_layer_free(SceneLayer *);
Mesh *scene_layer_insert(SceneLayer *, Mesh *);
Mesh *scene_layer_find(SceneLayer *, Mesh *);

/*Layer set*/
DynamicListStatus scene_layer_set_create(SceneLayerSet *, size_t);
SceneLayer *scene_layer_set_create_layer(SceneLayerSet *, const char *);
SceneLayer *scene_layer_set_find(SceneLayerSet *, const char *);
int scene_layer_set_delete(SceneLayerSet *, const char *);
void scene_layer_set_free(SceneLayerSet *);
Mesh *scene_layer_set_insert_mesh(SceneLayerSet *, const char *, Mesh *);
void scene_layer_set_insert_mesh_ref_list(SceneLayerSet *, const char *,
                                          MeshRefList *);

/*Utils*/
void scene_layer_set_print_layer(SceneLayerSet *, const char *);
#endif
