#ifndef _DEBUG_MANAGER_H_
#define _DEBUG_MANAGER_H_

#include "runtime/material/manager.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/ref_list.h"

enum {
  DEBUG_OBJECT_COUNT = 2,
  DEBUG_UNDEFINED = 0,
};

typedef enum {
  DebugObject_Ray,
  DebugObject_View,
} DebugObject;

/*
  Developer visualisation: rays and texture view previews. Owned by the
  engine, next to HelperManager and SelectionManager. Unlike helpers, debug
  objects are not tied to scene objects and are not selectable.
*/
typedef struct {
  MeshRefList objects[DEBUG_OBJECT_COUNT];

  MaterialManager *materials; // owns ray_material

  const Material *ray_material; // shared green wireframe for every ray
} DebugManager;

EXTERN_C_BEGIN

void debug_manager_init(DebugManager *, MaterialManager *);
void debug_manager_destroy(DebugManager *);

static inline MeshRefList *debug_manager_objects(DebugManager *debug,
                                                 DebugObject type) {
  return &debug->objects[type];
}

EXTERN_C_END

#endif
