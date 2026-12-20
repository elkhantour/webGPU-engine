#ifndef _HELPER_ADD_H_
#define _HELPER_ADD_H_

#include "runtime/camera/camera.h"
#include "runtime/helper/helper.h"
#include "runtime/light/light.h"
#include "runtime/material/manager.h"
#include "runtime/probe/reflection/grid.h"
#include "runtime/probe/reflection/plane.h"
#include "runtime/viewport/viewport.h"

/*
  Creates the helper of an object that already exists (in the scene or
  elsewhere). The manager picks the helper slot and supplies its cached
  materials, so callers only describe the view and the target.

  Returns the new Helper, or NULL when the helper list is full.
*/

typedef struct {
  Camera *camera;     // active camera (billboards face it)
  Viewport *viewport; //
  // index of the target in its own list (light, camera list...).
  // Ignored for probes. Will go away once targets are referenced by id.
  size_t target_list_index;
} HelperAddDescriptor;

/* === Lights === */
Helper *helper_manager_add_point_light(HelperManager *, PointLight *,
                                       const LightCreateFlag,
                                       const HelperAddDescriptor *);
Helper *helper_manager_add_spot_light(HelperManager *, SpotLight *,
                                      const LightCreateFlag,
                                      const HelperAddDescriptor *);
Helper *helper_manager_add_sun_light(HelperManager *, SunLight *,
                                     const LightCreateFlag,
                                     const HelperAddDescriptor *);
Helper *helper_manager_add_ambient_light(HelperManager *, AmbientLight *,
                                         const HelperAddDescriptor *);

/* === Probes === */
Helper *helper_manager_add_probe_reflection_grid(HelperManager *,
                                                 ProbeReflectionGrid *,
                                                 const HelperAddDescriptor *);
Helper *helper_manager_add_probe_reflection_plane(HelperManager *,
                                                  ProbeReflectionPlane *,
                                                  const HelperAddDescriptor *);

/* === Cameras === */
Helper *helper_manager_add_camera(HelperManager *, Camera *,
                                  const HelperAddDescriptor *);

/* === Grid (single editor floor grid, owned by the manager) === */
Mesh *helper_manager_add_grid(HelperManager *, MaterialManager *);

#endif
