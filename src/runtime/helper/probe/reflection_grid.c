#include "reflection_grid.h"

#include <cglm/types.h>
#include <cglm/vec3.h>
#include <stddef.h>
#include <stdint.h>

#include "backend/logger.h"
#include "backend/registry.h"
#include "backend/resource_manager.h"
#include "backend/ubo.h"
#include "resources/loader/mbin.h"
#include "runtime/helper/builder/wireframe.h"
#include "runtime/helper/helper.h"
#include "runtime/helper/list.h"
#include "runtime/helper/transform.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/transform.h"
#include "runtime/primitive/primitive.h"
#include "runtime/probe/reflection/reflection.h"
#include "runtime/probe/reflection/grid.h"
#include "runtime/probe/reflection/probe.h"
#include "utils/color.h"

void helper_probe_reflection_grid_create(Helper *helper,
                                         ProbeReflectionGrid *grid,
                                         const HelperCreateDescriptor *desc) {

  // 1 bound cube + (x * y * z probes)
  const uint16_t helper_mesh_count =
      1 + grid->count[0] * grid->count[1] * grid->count[2];
  helper_create(helper, helper_mesh_count, "Probe Reflection Grid",
                RegEntryType_Helper_ProbeReflectionGrid);

  /*

    ===== Create Bound Cubes =====

   */

  HelperItem *bound_cube = helper_new_item(helper);
  bound_cube->mesh = rem_new_mesh();
  bound_cube->target = grid;
  bound_cube->target_list_index = desc->target_list_index; // necessary ?

  Primitive cube_primitive;
  // TODO: cache MBIN
  loader_mbin_load_primitive(&(MBINLoadPrimitiveDescriptor){
      .path = PATH_MBIN("cube.mbin"),
      .primitive = &cube_primitive,
  });

  HelperCreateWireframeDescriptor wireframe_desc = {
      .material = desc->materials[HelperMaterial_Wireframe_Red],
      .index = &cube_primitive.index,
      .vertex = &cube_primitive.vertex,
      .name = "helper probe reflection bound",
  };

  vec3 padded_size;
  glm_vec3_scale(grid->scale, 2.2f, padded_size);
  helper_create_wireframe(bound_cube->mesh, &wireframe_desc);

  mesh_set_scale(bound_cube->mesh, padded_size);

  bound_cube->transform_callback[GizmoMode_Position] =
      helper_transform_probe_reflection_grid_bound_set_position;
  bound_cube->transform_callback[GizmoMode_Rotation] =
      helper_transform_probe_reflection_grid_set_rotation;
  bound_cube->transform_callback[GizmoMode_Scale] =
      helper_transform_probe_reflection_grid_bound_set_scale;

  /*

    ===== Create Probes Cubes =====

   */
  for (size_t i = 0; i < grid->probes.count; i++) {

    HelperItem *probe = helper_new_item(helper);
    if (probe == NULL) {
      logger_add(LoggerFlag_Warning,
                 "Couldn't create new item for probe helper.");
      break;
    }

    probe->mesh = rem_new_mesh();
    probe->target = &grid->probes.entries[i];
    probe->target_list_index = i;

    helper_create_wireframe(probe->mesh, &wireframe_desc);

    mesh_set_scale(probe->mesh, (vec3){0.6f, 0.6f, 0.6f});
    mesh_set_position(probe->mesh, grid->probes.entries[i]->position);

    probe->transform_callback[GizmoMode_Position] =
        helper_transform_probe_reflection_grid_set_position;
    probe->transform_callback[GizmoMode_Rotation] =
        helper_transform_probe_reflection_grid_set_rotation;
    probe->transform_callback[GizmoMode_Scale] =
        helper_transform_probe_reflection_grid_set_scale;

    mesh_child_add(bound_cube->mesh, probe->mesh);
  }
}
