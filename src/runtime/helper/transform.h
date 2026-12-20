#ifndef _HELPER_TRANSFORM_H_
#define _HELPER_TRANSFORM_H_

#include "backend/renderer/renderer.h"
#include "backend/ubo.h"
#include "runtime/helper/helper.h"
#include "runtime/light/list.h"
#include "runtime/probe/probe.h"

EXTERN_C_BEGIN

/*
  Helper transforms: what happens to a helper's target (light, camera, probe)
  and its meshes when the gizmo moves it.

  Two levels:
  - helper_apply_transform: the whole Helper. Runs the callback of the given
    gizmo mode on every item. This is what the gizmo / editor calls.
  - helper_transform_<type>_set_<mode>: one item. Assigned to
    HelperItem.transform_callback by each builder (light/point.c...).
*/

void helper_apply_transform(const HelperTransform *, GizmoMode);

// clang-format off
#define HELPER_GENERIC_ITEMS(_)                \
  _(  Camera,         camera                 )

#define HELPER_LIGHT_ITEMS(_)                  \
  _(  PointLight,     point_light            ) \
  _(  AmbientLight,   ambient_light          ) \
  _(  SunLight,       sun_light              ) \
  _(  SpotLight,      spot_light             )

/* Shadow (update shadow pass on transform) */
#define HELPER_SHADOW_ITEMS(_)                 \
  _(  PointLight,     point_light_shadow     ) \
  _(  SunLight,       sun_light_shadow       ) \
  _(  SpotLight,      spot_light_shadow      )
// clang-format on

/* === Camera & Lights (per item) === */
#define _(Type, Label)                                                         \
  void helper_transform_##Label##_set_position(const HelperItemTransform *);   \
  void helper_transform_##Label##_set_rotation(const HelperItemTransform *);   \
  void helper_transform_##Label##_set_scale(const HelperItemTransform *);

HELPER_GENERIC_ITEMS(_)
HELPER_LIGHT_ITEMS(_)
HELPER_SHADOW_ITEMS(_)
#undef _

/* === Probe Reflection Grid === */
void helper_transform_probe_reflection_grid_bound_set_position(
    const HelperItemTransform *);
void helper_transform_probe_reflection_grid_bound_set_scale(
    const HelperItemTransform *);

void helper_transform_probe_reflection_grid_set_position(
    const HelperItemTransform *);
void helper_transform_probe_reflection_grid_set_rotation(
    const HelperItemTransform *);
void helper_transform_probe_reflection_grid_set_scale(
    const HelperItemTransform *);

/* === Probe Reflection Plane === */
void helper_transform_probe_reflection_plane_update_mesh_uniform(
    const HelperItemTransform *);

void helper_transform_probe_reflection_plane_set_position(
    const HelperItemTransform *);
void helper_transform_probe_reflection_plane_set_rotation(
    const HelperItemTransform *);
void helper_transform_probe_reflection_plane_set_scale(
    const HelperItemTransform *);

EXTERN_C_END

#endif
