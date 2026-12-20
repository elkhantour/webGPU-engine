#ifndef _SELECTION_H_
#define _SELECTION_H_

#include "backend/registry.h"

#include <cglm/types.h>
#include <stddef.h>

#include "backend/renderer/renderer.h"
#include "emscripten/html5.h"
#include "runtime/engine/ubo.h"
#include "runtime/gizmo/gizmo.h"
#include "runtime/helper/helper.h"
#include "runtime/material/manager.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/ref_list.h"
#include "runtime/scene/scene.h"
#include "runtime/selection/filter.h"

enum {
  SELECTION_LIST_CAPACITY = 6,
  SELECTION_TYPE_COUNT = 3,
};

typedef enum {
  SelectionType_Mesh,
  SelectionType_MeshShadow, // update shadow map on move
  SelectionType_Helper,
} SelectionType;

/*
  What the selection works with. All owned elsewhere (engine), the manager only
  keeps the pointers. Only the scene changes during the lifetime: see
  selection_manager_set_scene.
*/
typedef struct {
  Scene *scene; // active scene: raycasts, routing, lights/probes
  Renderer *renderer;
  Gizmo *gizmo;
  HelperManager *helpers;
  MaterialManager *materials;
  EngineUBO *ubo;
} SelectionManagerDescriptor;

/*
  Everything about selection goes through the manager: what can be selected,
  what is selected, its highlight and the gizmo that transforms it.
  Owned by the engine, like HelperManager.

  Created without a descriptor (NULL), it is data only: no events, highlight
  or gizmo. With one, it also registers its mouse/key events (events.c), which
  receive the manager itself as their data.
*/
typedef struct {
  SelectionFilter filters[SELECTION_TYPE_COUNT];

  // all NULL: data only
  Scene *scene;
  Renderer *renderer;
  Gizmo *gizmo;
  HelperManager *helpers;
  MaterialManager *materials;
  EngineUBO *ubo; // used while transforming objects

  // handles of the active gizmo mode, read by the gizmo raycast
  MeshRefListArray gizmo_raycast;
} SelectionManager;

EXTERN_C_BEGIN

/* === Lifetime === */
void selection_manager_init(SelectionManager *,
                            const SelectionManagerDescriptor *);
// active scene changed: move the events (camera raycasts, owner) to it
void selection_manager_set_scene(SelectionManager *, Scene *);
void selection_manager_destroy(SelectionManager *);

/* === Registration (what can be selected) === */
void selection_manager_register_mesh_ref_list(SelectionManager *, MeshRefList *,
                                              reg_id_t, const SelectionType);

void selection_manager_register_mesh(SelectionManager *, Mesh *, reg_id_t,
                                     const SelectionType);

void selection_manager_unregister_mesh(SelectionManager *, Mesh *,
                                       const SelectionType);

/* === Selection (data only) === */
size_t selection_manager_count(SelectionManager *);
void selection_manager_average_position(SelectionManager *, vec3 *);

SelectionFilter *selection_manager_find_filter_of_mesh(SelectionManager *,
                                                       Mesh *, bool *,
                                                       size_t *);
void selection_manager_empty(SelectionManager *);
void selection_manager_all(SelectionManager *);
void selection_manager_cache_initial_attributes(SelectionManager *,
                                                const GizmoMode);
void selection_manager_clear_initial_attributes(SelectionManager *);

static inline SelectionFilter *
selection_manager_filter(SelectionManager *selection,
                         const SelectionType type) {
  return &selection->filters[type];
}

/* === Editor (need the descriptor; no-op when data only) === */

// select / deselect a mesh (shift keeps the current selection),
// then update the gizmo and the highlight
void selection_manager_toggle_mesh(SelectionManager *, Mesh *);

// nothing selected: select everything. Otherwise: deselect everything.
void selection_manager_toggle_all(SelectionManager *);

// re-apply the highlight of every filter to the current selection
void selection_manager_refresh_highlight(SelectionManager *);

// show the gizmo at the selection's average position, or hide it if empty
void selection_manager_sync_gizmo(SelectionManager *);

void selection_manager_set_gizmo_mode(SelectionManager *, GizmoMode);

EXTERN_C_END

#endif
