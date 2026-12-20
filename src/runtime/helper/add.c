#include "add.h"

#include "backend/logger.h"
#include "backend/resource_manager.h"
#include "runtime/helper/camera/camera.h"
#include "runtime/helper/grid/grid.h"
#include "runtime/helper/light/light.h"
#include "runtime/helper/list.h"
#include "runtime/helper/probe/reflection_grid.h"
#include "runtime/helper/probe/reflection_plane.h"
#include "runtime/material/uniform.h"

/*
  Shared first step: take a helper slot and fill the create descriptor with
  the manager's cached materials. Returns NULL when the list is full.
*/
static Helper *helper_manager_begin(HelperManager *helpers,
                                    const HelperAddDescriptor *desc,
                                    size_t target_list_index,
                                    HelperCreateDescriptor *create_desc) {

  Helper *helper = helper_manager_new_helper(helpers);
  if (helper == NULL) {
    logger_add(LoggerFlag_Error, "Helper list capacity reached maximum.");
    return NULL;
  }

  *create_desc = (HelperCreateDescriptor){
      .camera = desc->camera,
      .viewport = desc->viewport,
      .target_list_index = target_list_index,
      .materials = helpers->materials,
  };
  return helper;
}

/* === Lights === */

Helper *helper_manager_add_point_light(HelperManager *helpers,
                                       PointLight *light,
                                       const LightCreateFlag flag,
                                       const HelperAddDescriptor *desc) {
  HelperCreateDescriptor create;
  Helper *helper =
      helper_manager_begin(helpers, desc, desc->target_list_index, &create);
  if (helper == NULL)
    return NULL;

  if (flag & LightCreateFlag_Shadow)
    helper_point_light_shadow_create(helper, light, &create);
  else
    helper_point_light_create(helper, light, &create);
  return helper;
}

Helper *helper_manager_add_spot_light(HelperManager *helpers, SpotLight *light,
                                      const LightCreateFlag flag,
                                      const HelperAddDescriptor *desc) {
  HelperCreateDescriptor create;
  Helper *helper =
      helper_manager_begin(helpers, desc, desc->target_list_index, &create);
  if (helper == NULL)
    return NULL;

  if (flag & LightCreateFlag_Shadow)
    helper_spot_light_shadow_create(helper, light, &create);
  else
    helper_spot_light_create(helper, light, &create);
  return helper;
}

Helper *helper_manager_add_sun_light(HelperManager *helpers, SunLight *light,
                                     const LightCreateFlag flag,
                                     const HelperAddDescriptor *desc) {
  HelperCreateDescriptor create;
  Helper *helper =
      helper_manager_begin(helpers, desc, desc->target_list_index, &create);
  if (helper == NULL)
    return NULL;

  if (flag & LightCreateFlag_Shadow)
    helper_sun_light_shadow_create(helper, light, &create);
  else
    helper_sun_light_create(helper, light, &create);
  return helper;
}

Helper *helper_manager_add_ambient_light(HelperManager *helpers,
                                         AmbientLight *light,
                                         const HelperAddDescriptor *desc) {
  HelperCreateDescriptor create;
  Helper *helper =
      helper_manager_begin(helpers, desc, desc->target_list_index, &create);
  if (helper == NULL)
    return NULL;

  helper_ambient_light_create(helper, light, &create);
  return helper;
}

/* === Probes === */

Helper *
helper_manager_add_probe_reflection_grid(HelperManager *helpers,
                                         ProbeReflectionGrid *grid,
                                         const HelperAddDescriptor *desc) {
  // the grid's items index its own probes, so no outer list index
  HelperCreateDescriptor create;
  Helper *helper = helper_manager_begin(helpers, desc, 0, &create);
  if (helper == NULL)
    return NULL;

  helper_probe_reflection_grid_create(helper, grid, &create);
  return helper;
}

Helper *
helper_manager_add_probe_reflection_plane(HelperManager *helpers,
                                          ProbeReflectionPlane *probe,
                                          const HelperAddDescriptor *desc) {
  HelperCreateDescriptor create;
  Helper *helper =
      helper_manager_begin(helpers, desc, HELPER_TARGET_UNDEFINED, &create);
  if (helper == NULL)
    return NULL;

  helper_probe_reflection_plane_create(helper, probe, &create);
  return helper;
}

/* === Cameras === */

Helper *helper_manager_add_camera(HelperManager *helpers, Camera *camera,
                                  const HelperAddDescriptor *desc) {
  HelperCreateDescriptor create;
  Helper *helper =
      helper_manager_begin(helpers, desc, desc->target_list_index, &create);
  if (helper == NULL)
    return NULL;

  helper_camera_create(helper, camera, &create);
  return helper;
}

/* === Grid === */

Mesh *helper_manager_add_grid(HelperManager *helpers,
                              MaterialManager *materials) {

  Mesh *grid = rem_new_mesh();
  GridMaterialUniform uniform = {
      .size = 100.0f,
      .cell_size = 100.0f,
      .thickness = 44.0f,
      .color = {0.5f, 0.5f, 0.5f, 1.0f},
  };

  helper_grid_create(grid, materials, &uniform);
  helpers->grid = grid;
  return grid;
}
