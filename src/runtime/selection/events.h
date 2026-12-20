#ifndef _SELECTION_EVENTS_H_
#define _SELECTION_EVENTS_H_

/*
  INTERNAL to the selection module (core.c). Use selection_manager_* instead.
*/

#include "backend/ubo.h"
#include "runtime/probe/reflection/grid.h"
#include "runtime/probe/reflection/plane.h"
#include "runtime/selection/selection.h"

EXTERN_C_BEGIN

// called by selection_manager_init / _set_scene / _destroy (not data only)
void selection_events_register(SelectionManager *);
void selection_events_unregister(SelectionManager *);

// TODO: not selection specific (probe bounds vs mesh), move it out
void selection_event_mesh_update_probe_uniform(Mesh *,
                                               ProbeReflectionGridList *,
                                               ProbeReflectionPlaneList *,
                                               UBO *);

EXTERN_C_END

#endif
