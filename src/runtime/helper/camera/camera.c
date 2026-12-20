#include "camera.h"

#include <stddef.h>
#include <stdint.h>

#include "backend/registry.h"
#include "backend/resource_manager.h"
#include "backend/theme/theme.h"
#include "resources/loader/mbin.h"
#include "runtime/camera/camera.h"
#include "runtime/geometry/vertex/attribute.h"
#include "runtime/geometry/vertex/group.h"
#include "runtime/geometry/vertex/index.h"
#include "runtime/helper/builder/builder.h"
#include "runtime/helper/helper.h"
#include "runtime/helper/list.h"
#include "runtime/helper/transform.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/topology/base.h"
#include "runtime/mesh/topology/wireframe.h"
#include "runtime/mesh/transform.h"
#include "runtime/primitive/primitive.h"
#include "utils/color.h"
#include "utils/path.h"

void helper_camera_create(Helper *helper, Camera *camera,
                          const HelperCreateDescriptor *desc) {

  const uint8_t helper_mesh_count = 2;
  helper_create(helper, helper_mesh_count, "Camera",
                RegEntryType_Helper_Camera);

  // create new mesh in the mesh list
  HelperItem *icon = helper_new_item(helper);
  icon->mesh = rem_new_mesh();
  icon->target = camera;
  icon->target_list_index = desc->target_list_index;

  const ThemeIconCell *icon_uv = theme_icon_cell(&g_theme, ThemeIcon_Camera);

  // create icon mesh
  helper_create_billboard(icon->mesh,
                          &(HelperCreateBillboardDescriptor){
                              .material = desc->materials[HelperMaterial_Icon],
                              .position = &camera->position,
                              .scale = &HELPER_BILLBOARD_SCALE,
                              .uv0 = {icon_uv->uv0[0], icon_uv->uv0[1]},
                              .uv1 = {icon_uv->uv1[0], icon_uv->uv1[1]},
                          });

  // create box mesh
  Primitive cube_primitive;
  loader_mbin_load_primitive(&(MBINLoadPrimitiveDescriptor){
      .path = PATH_MBIN("cube.mbin"),
      .primitive = &cube_primitive,
  });

  // set callback
  icon->transform_callback[GizmoMode_Position] =
      helper_transform_camera_set_position;
  icon->transform_callback[GizmoMode_Rotation] =
      helper_transform_camera_set_rotation;
  icon->transform_callback[GizmoMode_Scale] = helper_transform_camera_set_scale;

  HelperItem *cube = helper_new_item(helper);
  cube->mesh = rem_new_mesh();
  // create manually wirerfame since helper is part of fixed rendering, so the
  // mesh topology generation isn't automatically handled.
  helper_create_wireframe(
      cube->mesh,
      &(HelperCreateWireframeDescriptor){
          .material = desc->materials[HelperMaterial_Wireframe_Orange],
          .vertex = &cube_primitive.vertex,
          .index = &cube_primitive.index,
          .name = "helper camera",
      });

  // init vertex groups
  VertexGroupSet *cube_group = &cube->mesh->topology.base.group;
  if (vertex_group_set_create(cube_group, VERTEX_GROUP_CAPACITY_DEFAULT) ==
      VertexGroupStatus_Success) {

    vertex_group_set_insert(cube_group,
                            &(VertexGroup){
                                .name = "front",
                                .entries = (vindex_t[]){0, 2, 4, 10},
                                .count = 4,
                                .capacity = 4,
                            });

    vertex_group_set_insert(cube_group, &(VertexGroup){
                                            .name = "back",
                                            .entries = (vindex_t[]){1, 9, 7, 8},
                                            .count = 4,
                                            .capacity = 4,
                                        });
  }

  // translate cube upward
  mesh_set_position(cube->mesh, (vec3){0.0f, 1.0f, 0.0f});

  // set callback
  cube->transform_callback[GizmoMode_Position] =
      helper_transform_camera_set_position;
  cube->transform_callback[GizmoMode_Rotation] =
      helper_transform_camera_set_rotation;
  cube->transform_callback[GizmoMode_Scale] = helper_transform_camera_set_scale;

  // set fov deformation
  helper_camera_fov(helper, 90.0f);
}

void helper_camera_lookat(Helper *helper, vec3 position, vec3 target) {

  // update icon position
  Mesh *icon = helper->items.entries[0].mesh;
  mesh_set_position(icon, position);

  // update camera matrix
  // camera_lookat(helper->target, position, target);

  // update helper cube mesh rotation
  Mesh *cube = helper->items.entries[1].mesh;
  mesh_lookat(cube, position, target);
}

/**
   Deform camera helper mesh according to fov
   (Goes from cube to prism)
 */
void helper_camera_fov(Helper *helper, float fov) {

  /**
        checked on blender to get faces vertex indices:

             4.-----------.0     Back (CW):  4, 0, 1, 5
             /|          /|      Front (CW): 6, 2, 3, 7
            / |         / |
          6'--+--------'2 |
           |  |        |  |
           | 5'--------|--'1
           | /         | /
           |/          |/
          7'-----------'3

   */

  size_t cube_mesh_id = 1;

  Mesh *cube = helper->items.entries[cube_mesh_id].mesh;
  // get vertex attributes + index for line mesh composition
  VertexAttribute *cube_base_attribute = mesh_topology_base(cube).attribute;

  VertexGroupSet *cube_group = &cube->topology.base.group;
  VertexGroup *back_face = vertex_group_set_find(cube_group, "back");

  mesh_topology_base_set_position(&cube->topology.base, back_face,
                                  &(vec3){0.0f, 0.0f, -1.0f});

  mesh_topology_base_set_scale(&cube->topology.base, back_face,
                               &(vec3){0.5f, 0.5f, 0.5f});

  // update wireframe topology according to base
  mesh_topology_wireframe_update(&cube->topology.base,
                                 &cube->topology.wireframe);
}
