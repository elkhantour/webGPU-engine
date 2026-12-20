#include "./ambient.h"

#include <stddef.h>

#include "backend/registry.h"
#include "backend/resource_manager.h"
#include "backend/theme/theme.h"
#include "runtime/helper/builder/builder.h"
#include "runtime/helper/helper.h"
#include "runtime/helper/list.h"
#include "runtime/helper/transform.h"
#include "runtime/light/light.h"
#include "runtime/mesh/transform.h"

/**
   Insert Ambient light gizmo mesh to the helper
 */
void helper_ambient_light_create(Helper *helper, AmbientLight *light,
                                 const HelperCreateDescriptor *desc) {

  // define mesh
  const size_t gizmo_mesh_count = 1;
  helper_create(helper, gizmo_mesh_count, "Ambient Light",
                RegEntryType_Helper_AmbientLight);

  // get new mesh pointer from main mesh helper
  HelperItem *icon = helper_new_item(helper);
  icon->mesh = rem_new_mesh();
  icon->target_list_index = desc->target_list_index;
  icon->target = light;

  const ThemeIconCell *icon_uv =
      theme_icon_cell(&g_theme, ThemeIcon_AmbientLight);

  // create icon mesh
  helper_create_billboard(icon->mesh,
                          &(HelperCreateBillboardDescriptor){
                              .material = desc->materials[HelperMaterial_Icon],
                              .position = &light->position,
                              .scale = &HELPER_BILLBOARD_SCALE,
                              .uv0 = {icon_uv->uv0[0], icon_uv->uv0[1]},
                              .uv1 = {icon_uv->uv1[0], icon_uv->uv1[1]},
                          });

  // set callback
  icon->transform_callback[GizmoMode_Position] =
      helper_transform_ambient_light_set_position;
  icon->transform_callback[GizmoMode_Rotation] =
      helper_transform_ambient_light_set_rotation;
  icon->transform_callback[GizmoMode_Scale] =
      helper_transform_ambient_light_set_scale;
}

// accessor
void helper_ambient_light_get_position(Helper *helper, vec3 value) {
  glm_vec3_copy(((AmbientLight *)helper->origin->target)->position, value);
}
void helper_ambient_light_get_rotation(Helper *helper, vec3 value) {
  glm_vec3_copy((vec3){0.0f, 0.0f, 0.0f}, value);
}
void helper_ambient_light_get_scale(Helper *helper, vec3 value) {
  glm_vec3_copy((vec3){0.0f, 0.0f, 0.0f}, value);
}
