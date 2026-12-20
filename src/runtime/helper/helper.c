#include "./helper.h"
#include "runtime/geometry/line/line.h" // LINE_THICKNESS_STRONG
#include "runtime/helper/builder/wireframe.h"
#include "runtime/helper/list.h"
#include "runtime/material/manager.h"
#include "runtime/material/material.h"
#include "runtime/material/uniform.h"
#include "utils/color.h"
#include <stdint.h>

HelperStatus helper_manager_init(HelperManager *helpers,
                                 MaterialManager *manager,
                                 WGPUTextureView icon_view) {

  helpers->grid = NULL;

  if (helper_list_create(&helpers->list, HELPER_LIST_CAPACITY_DEFAULT) !=
      DynamicListStatus_Success)
    return HelperStatus_UndefError;

  // wireframe materials: color + line thickness
  const struct {
    HelperMaterial slot;
    const float *color;
    float thickness;
  } wireframes[] = {
      {HelperMaterial_Wireframe_Black, (float[4]){0.0f, 0.0f, 0.0f, 1.0f},
       HELPER_WIREFRAME_LINE_THICKNESS},
      {HelperMaterial_Wireframe_Red, COLOR_GIZMO_X,
       HELPER_WIREFRAME_LINE_THICKNESS},
      {HelperMaterial_Wireframe_Green, COLOR_GIZMO_Y,
       HELPER_WIREFRAME_LINE_THICKNESS},
      {HelperMaterial_Wireframe_Blue, COLOR_GIZMO_Z,
       HELPER_WIREFRAME_LINE_THICKNESS},
      {HelperMaterial_Wireframe_Orange, (float[4]){1.0f, 0.7f, 0.4f, 1.0f},
       HELPER_WIREFRAME_LINE_THICKNESS},
      {HelperMaterial_Wireframe_Selected, (float[4]){1.0f, 0.0f, 0.0f, 1.0f},
       LINE_THICKNESS_STRONG},
  };

  for (size_t i = 0; i < sizeof(wireframes) / sizeof(wireframes[0]); i++) {
    WireframeMaterialUniform params = {.thickness = wireframes[i].thickness};
    // rgb from the table, alpha forced to 1 (it was left at 0 before)
    glm_vec3_copy((float *)wireframes[i].color, params.color);
    params.color[3] = 1.0f;
    helpers->materials[wireframes[i].slot] =
        material_new(manager, Material_Wireframe, &params);
  }

  // billboard icons: one material for the whole atlas (icons differ by uv)
  helpers->materials[HelperMaterial_Icon] =
      material_new(manager, Material_Billboard, NULL);
  material_set_texture(manager, helpers->materials[HelperMaterial_Icon], 0,
                       icon_view);

  return HelperStatus_Success;
}

HelperStatus helper_manager_destroy(HelperManager *helpers,
                                    MaterialManager *manager) {

  for (size_t i = 0; i < helpers->list.count; i++)
    helper_destroy(&helpers->list.entries[i]);
  helper_list_destroy(&helpers->list);

  for (uint8_t i = 0; i < HelperMaterial_COUNT; i++)
    material_remove(manager, helpers->materials[i]);

  return HelperStatus_Success;
}

Helper *helper_manager_new_helper(HelperManager *helpers) {
  return helper_list_new_entry(&helpers->list);
}

HelperStatus helper_manager_remove_helper(HelperManager *helpers,
                                          Helper *helper) {
  // TODO: release the items' meshes once the resource manager exposes it
  helper_destroy(helper);
  return helper_list_remove(&helpers->list, helper) == DynamicListStatus_Success
             ? HelperStatus_Success
             : HelperStatus_UndefError;
}
