#include "reflection_plane.h"

#include <cglm/types.h>
#include <cglm/vec3.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "backend/registry.h"
#include "backend/resource_manager.h"
#include "backend/ubo.h"
#include "resources/loader/mbin.h"
#include "runtime/geometry/aabb/aabb.h"
#include "runtime/helper/builder/wireframe.h"
#include "runtime/helper/helper.h"
#include "runtime/helper/list.h"
#include "runtime/helper/transform.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/transform.h"
#include "runtime/mesh/uniform.h"
#include "runtime/primitive/primitive.h"
#include "runtime/probe/reflection/reflection.h"
#include "runtime/probe/reflection/plane.h"
#include "utils/color.h"
#include "utils/path.h"

void helper_probe_reflection_plane_create(Helper *helper,
                                          ProbeReflectionPlane *probe,
                                          const HelperCreateDescriptor *desc) {

  const uint16_t helper_mesh_count = 4;
  helper_create(helper, helper_mesh_count, "Probe Reflection Plane",
                RegEntryType_Helper_ProbeReflectionPlane);

  /*

     === Distance Cube ===

   */
  HelperItem *probe_cube = helper_new_item(helper);
  probe_cube->mesh = rem_new_mesh();

  Primitive primitive_cube;
  // TODO: cache MBIN
  loader_mbin_load_primitive(&(MBINLoadPrimitiveDescriptor){
      .path = PATH_MBIN("cube.mbin"),
      .primitive = &primitive_cube,
  });

  HelperCreateWireframeDescriptor wireframe_cube_desc = {
      .material = desc->materials[HelperMaterial_Wireframe_Black],
      .index = &primitive_cube.index,
      .vertex = &primitive_cube.vertex,
      .name = "helper probe reflection plane",
  };

  helper_create_wireframe(probe_cube->mesh, &wireframe_cube_desc);

  mesh_set_scale(probe_cube->mesh, (vec3){
                                       probe->scale[0],
                                       probe->distance,
                                       probe->scale[2],
                                   });
  mesh_set_position(probe_cube->mesh, probe->position);
  /*

    === Main refletion plane ===

   */
  HelperItem *probe_plane = helper_new_item(helper);
  probe_plane->mesh = rem_new_mesh();

  Primitive primitive;
  // TODO: cache MBIN
  loader_mbin_load_primitive(&(MBINLoadPrimitiveDescriptor){
      .path = PATH_MBIN("plane.mbin"),
      .primitive = &primitive,
  });

  HelperCreateWireframeDescriptor wireframe_desc = {
      .material = desc->materials[HelperMaterial_Wireframe_Black],
      .index = &primitive.index,
      .vertex = &primitive.vertex,
      .name = "helper probe reflection plane",
  };

  helper_create_wireframe(probe_plane->mesh, &wireframe_desc);

  mesh_set_scale(probe_plane->mesh, probe->scale);
  mesh_set_position(probe_plane->mesh, probe->position);

  mesh_child_add(probe_cube->mesh, probe_plane->mesh);

  /*

   === Normal Arrow ===

 */
  HelperItem *probe_arrow = helper_new_item(helper);
  probe_arrow->mesh = rem_new_mesh();

  Primitive primitive_arrow;
  // TODO: cache MBIN
  loader_mbin_load_primitive(&(MBINLoadPrimitiveDescriptor){
      .path = PATH_MBIN("arrow.mbin"),
      .primitive = &primitive_arrow,
  });

  HelperCreateWireframeDescriptor wireframe_arrow_desc = {
      .index = &primitive_arrow.index,
      .vertex = &primitive_arrow.vertex,
      .material = desc->materials[HelperMaterial_Wireframe_Black],
      .name = "helper probe reflection plane",
  };

  helper_create_wireframe(probe_arrow->mesh, &wireframe_arrow_desc);
  mesh_set_position(probe_arrow->mesh, probe->position);

  mesh_child_add(probe_cube->mesh, probe_arrow->mesh);

  // apply helper commons attributes
  for (uint8_t i = 0; i < helper->items.count; i++) {

    helper->items.entries[i].target = probe;
    helper->items.entries[i].target_list_index = HELPER_TARGET_UNDEFINED;

    helper->items.entries[i].transform_callback[GizmoMode_Position] =
        helper_transform_probe_reflection_plane_set_position;
    helper->items.entries[i].transform_callback[GizmoMode_Rotation] =
        helper_transform_probe_reflection_plane_set_rotation;
    helper->items.entries[i].transform_callback[GizmoMode_Scale] =
        helper_transform_probe_reflection_plane_set_scale;

    helper->items.entries[i].select_callback = helper_wireframe_select_callback;
    helper->items.entries[i].deselect_callback =
        helper_wireframe_deselect_callback;
  }
}
