#include "./point.h"

#include <cglm/vec3.h>
#include <stddef.h>
#include <stdint.h>

#include "backend/registry.h"
#include "backend/renderer/renderer.h"
#include "backend/resource_manager.h"
#include "backend/theme/theme.h"
#include "backend/ubo.h"
#include "runtime/helper/builder/builder.h"
#include "runtime/helper/helper.h"
#include "runtime/helper/list.h"
#include "runtime/helper/transform.h"
#include "runtime/light/light.h"
#include "runtime/light/list.h"
#include "runtime/light/uniform.h"
#include "runtime/mesh/transform.h"
#include "utils/projection.h"

static inline void
helper_point_light_update_transform_callback(Helper *, const LightCreateFlag);

static inline void
helper_point_light_create_common(Helper *, PointLight *,
                                 const HelperCreateDescriptor *,
                                 const LightCreateFlag);

void helper_point_light_create_common(Helper *helper, PointLight *light,
                                      const HelperCreateDescriptor *desc,
                                      const LightCreateFlag flag) {

  // define mesh
  const RegEntryType type = (flag & LightCreateFlag_Shadow)
                                ? RegEntryType_Helper_PointLightShadow
                                : RegEntryType_Helper_PointLight;

  const size_t gizmo_mesh_count = 1;
  helper_create(helper, gizmo_mesh_count, "Point Light", type);

  // get new mesh pointer from main mesh helper
  HelperItem *icon = helper_new_item(helper);
  icon->mesh = rem_new_mesh();
  icon->target = light;
  icon->target_list_index = desc->target_list_index;

  const ThemeIconCell *icon_uv =
      theme_icon_cell(&g_theme, ThemeIcon_PointLight);

  // create icon mesh
  helper_create_billboard(icon->mesh,
                          &(HelperCreateBillboardDescriptor){
                              .material = desc->materials[HelperMaterial_Icon],
                              .position = &light->position,
                              .scale = &HELPER_BILLBOARD_SCALE,
                              .uv0 = {icon_uv->uv0[0], icon_uv->uv0[1]},
                              .uv1 = {icon_uv->uv1[0], icon_uv->uv1[1]},
                          });
}

/**
   Insert Point light gizmo mesh to the helper
 */
void helper_point_light_create(Helper *helper, PointLight *light,
                               const HelperCreateDescriptor *desc) {

  helper_point_light_create_common(helper, light, desc, LightCreateFlag_None);
  helper_point_light_update_transform_callback(helper, LightCreateFlag_None);
}

// accessor
void helper_point_light_get_position(Helper *helper, vec3 value) {
  glm_vec3_copy(((PointLight *)helper->origin->target)->position, value);
}
void helper_point_light_get_rotation(Helper *helper, vec3 value) {
  glm_vec3_copy((vec3){0.0f, 0.0f, 0.0f}, value);
}
void helper_point_light_get_scale(Helper *helper, vec3 value) {
  glm_vec3_copy((vec3){0.0f, 0.0f, 0.0f}, value);
}

/**

    ▗▄▄▖▗▖ ▗▖ ▗▄▖ ▗▄▄▄  ▗▄▖ ▗▖ ▗▖
   ▐▌   ▐▌ ▐▌▐▌ ▐▌▐▌  █▐▌ ▐▌▐▌ ▐▌
    ▝▀▚▖▐▛▀▜▌▐▛▀▜▌▐▌  █▐▌ ▐▌▐▌ ▐▌
   ▗▄▄▞▘▐▌ ▐▌▐▌ ▐▌▐▙▄▄▀▝▚▄▞▘▐▙█▟▌

 */

static const helper_transform_callback
    light_transform_callback[][GIZMO_MODE_COUNT] = {
        [LightCreateFlag_None] =
            {
                [GizmoMode_Position] =
                    helper_transform_point_light_set_position,
                [GizmoMode_Rotation] =
                    helper_transform_point_light_set_rotation,
                [GizmoMode_Scale] = helper_transform_point_light_set_scale,
            },
        [LightCreateFlag_Shadow] =
            {
                [GizmoMode_Position] =
                    helper_transform_point_light_shadow_set_position,
                [GizmoMode_Rotation] =
                    helper_transform_point_light_set_rotation,
                [GizmoMode_Scale] = helper_transform_point_light_set_scale,
            },
};

/**
   Insert Shadowed Sun light gizmo mesh to the helper
 */
void helper_point_light_shadow_create(Helper *helper, PointLight *light,
                                      const HelperCreateDescriptor *desc) {

  helper_point_light_create_common(helper, light, desc, LightCreateFlag_Shadow);
  helper_point_light_update_transform_callback(helper, LightCreateFlag_Shadow);
}

void helper_point_light_update_transform_callback(Helper *helper,
                                                  const LightCreateFlag flag) {

  for (size_t i = 0; i < helper->items.count; i++)
    for (GizmoMode j = 0; j < GIZMO_MODE_COUNT; j++)
      helper->items.entries[i].transform_callback[j] =
          light_transform_callback[flag][j];
}
