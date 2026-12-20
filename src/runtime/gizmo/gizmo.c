#include "gizmo.h"

#include <cglm/vec3.h>
#include <stddef.h>

#include "./callback.h"
#include "./utils.h"
#include "backend/resource_manager.h"
#include "resources/loader/mbin.h"
#include "runtime/camera/camera.h"
#include "runtime/geometry/plane/plane.h"
#include "runtime/input/input.h"
#include "runtime/material/manager.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/ref_list.h"
#include "runtime/mesh/ref_list_transform.h"
#include "runtime/mesh/transform.h"
#include "runtime/primitive/plane.h"
#include "runtime/raycast/raycast.h"
#include "runtime/viewport/viewport.h"
#include "utils/path.h"
#include "utils/vector/vector.h"

static void gizmo_rotation_create(MeshRefList *, MeshRefList *,
                                  MaterialManager *);
static void gizmo_position_create(MeshRefList *, MeshRefList *,
                                  MaterialManager *);
static void gizmo_scale_create(MeshRefList *, MeshRefList *, MaterialManager *);

/**
   Create the three key transform gizmo handles (translate, rotate, scale) and
   set active handle.
 */
void gizmo_create(Gizmo *gizmo, MaterialManager *manager) {

  static const gizmo_create_handles_callback handles_create_func[] = {
      [GizmoMode_Position] = gizmo_position_create,
      [GizmoMode_Rotation] = gizmo_rotation_create,
      [GizmoMode_Scale] = gizmo_scale_create,
  };

  static const gizmo_transform_callback transform_callback_func[] = {
      [GizmoMode_Position] = gizmo_callback_position,
      [GizmoMode_Rotation] = gizmo_callback_rotation,
      [GizmoMode_Scale] = gizmo_callback_scale,
  };

  gizmo->mode = GizmoMode_Position;

  // init 'cache' attributes

  // Use for-loop and lookup tables to map the callbacks functions and creating
  // methods since all handles use the same approach.
  // 0 = Transform, 1 = Rotate, 2 = Scale
  for (size_t i = 0; i < GIZMO_AXIS_COUNT; i++) {

    // look up transform callbacks that will be called when a handle will be
    // clicked on
    gizmo->transform_callback[i] = transform_callback_func[i];

    // create handles (mesh / mesh axis)
    handles_create_func[i](&gizmo->handles[i], &gizmo->interactive_handles[i],
                           manager);
  }
}

/**
   Update function handles adding and removie the gizmo meshes from the
   destination list based on the mode.
   Since we can only have one gizmo at a time, automating this process prevent
   mistakes by adding multiple times the same gizmo or having two different ones
   at the same time.
 */
void gizmo_update_mode(Gizmo *gizmo, MeshRefList *dest_list, GizmoMode mode) {

  // search & remove active handles from the list
  gizmo_remove(gizmo, dest_list);

  // update active handle & mode
  gizmo->mode = mode;

  // insert new handles
  mesh_ref_list_append(&gizmo->handles[gizmo->mode], dest_list, NULL);
}

/**
   Search and remove the gizmo handle from the given mode in the destination
   list. Used to make a certain gizmo (translate, rot, scale) disappear in the
   scene (in case the selection went back to 0 as instance).
 */
void gizmo_remove(Gizmo *gizmo, MeshRefList *dest_list) {
  for (size_t i = 0; i < gizmo->handles[gizmo->mode].count; i++)
    mesh_ref_list_remove(dest_list, gizmo->handles[gizmo->mode].entries[i]);
}

/**
   Transform handle, used to set the handles at the center of selection.
 */

void gizmo_set_position(Gizmo *gizmo, vec3 position) {

  for (size_t i = 0; i < gizmo->handles[gizmo->mode].count; i++) {
    Mesh *mesh = gizmo->handles[gizmo->mode].entries[i];
    mesh_set_position(mesh, position);
  }
}

void gizmo_set_rotation_add(Gizmo *gizmo, vec3 value, const Axis axis) {

  for (size_t i = 0; i < gizmo->handles[gizmo->mode].count; i++) {
    Mesh *mesh = gizmo->handles[gizmo->mode].entries[i];
    mesh_set_rotation_axis_add(mesh, value, axis);
  }
}

/**
   Search the mesh in the gizmo active handles, depending on the mesh index
   the axis is defined (0 = X, 1 = Y, 2 = Z).

   Function prmarily used in raycast selection to retrieve the axis depending
   on the clicked gizmo arrow/ scale or rotation handle.
 */
void gizmo_set_axis_from_mesh(Gizmo *gizmo, const Mesh *mesh) {

  for (size_t j = 0; j < gizmo->interactive_handles[gizmo->mode].count; j++)
    if (gizmo->interactive_handles[gizmo->mode].entries[j] == mesh)
      gizmo->axis = j;
}

/**
   Main "activator" for the gizmo transform. Called when user selected meshes
   and clicked on one of the gizmo axes.

   Key operations:
   1. Define gizmo active axis based on the handle clicked on (X/Y/Z)

   2. Define gizmo active handles (trans/rot/scale) based on current gizmo
   mode. Gizmo active handles kinda acts as a trigger to tell the loop check
   that the gizmo is ready to move object during polling.

   3. Finally cache gizmo initial offset position projected on the right axis.

   Since the transformation is based on a Delta factor, we need to store
   initial values on click such as "angle" or "initial delta" to calculate the
   correct offset.

 */
void gizmo_set_active(Gizmo *gizmo, Camera *camera, Viewport *viewport) {

  // cache gizmo init position
  gizmo_origin(gizmo, &gizmo->cache.gizmo_init_position);

  // get direction from camera
  if (gizmo->axis == Axis_View) {
    glm_vec3_copy(camera->forward, gizmo->cache.axis_direction);
  } else {
    // get world direction from axis
    vec_world_axis(gizmo->axis, &gizmo->cache.axis_direction);
  }

  // init delta
  Raycast raycast;
  raycast_project_from_screen(
      &raycast, gizmo->axis,
      &(RaycastProjectScreenToAxis){
          .origin = &camera->position,
          .target = &gizmo->cache.gizmo_init_position,
          .axis_direction = &gizmo->cache.axis_direction,
          .view = &camera->view,
          .projection = &viewport->projection,
          .x = g_input.mouse.x,
          .y = g_input.mouse.y,
          .width = viewport->width,
          .height = viewport->height,
      },
      &gizmo->cache.init_delta);

  // define init distance
  gizmo->cache.init_distance = glm_vec3_distance(
      gizmo->cache.gizmo_init_position, gizmo->cache.init_delta);

  // cache inverted distance (since div is expensive)
  gizmo->cache.init_inv_distance = 1.0f / gizmo->cache.init_distance;

  // rotation => angle based, so need to project ray to an infinite plane
  if (gizmo->mode == GizmoMode_Rotation) {

    // init plane
    inf_plane_create(&gizmo->cache.plane, gizmo->cache.gizmo_init_position,
                     gizmo->cache.axis_direction);

    // update init delta
    raycast_hit_inf_plane(&raycast, &gizmo->cache.plane,
                          &gizmo->cache.init_delta);
  }
}

static void gizmo_rotation_create(MeshRefList *visual_list,
                                  MeshRefList *interactive_list,
                                  MaterialManager *manager) {

  mesh_ref_list_create(visual_list, 4);

  // sphere mask first
  Mesh *sphere = rem_new_mesh();
  Primitive sphere_primitive;
  loader_mbin_load_primitive(&(MBINLoadPrimitiveDescriptor){
      .path = PATH_MBIN("rotate_mask.mbin"),
      .primitive = &sphere_primitive,
  });

  gizmo_create_mesh(sphere, &sphere_primitive, manager,
                    (color){0.2f, 0.2f, 0.2f, 0.0f});

  mesh_ref_list_insert(visual_list, sphere);

  primitive_destroy(&sphere_primitive);

  // create axis then
  gizmo_create_handles(visual_list, interactive_list, manager,
                       PATH_MBIN("rotate.mbin"), GLM_VEC3_ZERO);
}

static void gizmo_scale_create(MeshRefList *visual_list,
                               MeshRefList *interactive_list,
                               MaterialManager *manager) {

  gizmo_create_handles(visual_list, interactive_list, manager,
                       PATH_MBIN("scale.mbin"), (vec3){0.0f, 0.1f, 0.0f});
}

void gizmo_position_create(MeshRefList *visual_list,
                           MeshRefList *interactive_list,
                           MaterialManager *manager) {

  gizmo_create_handles(visual_list, interactive_list, manager,
                       PATH_MBIN("translate.mbin"), (vec3){0.0f, 0.1f, 0.0f});

  Primitive prim_plane = primitive_plane();
  Mesh *plane[GIZMO_AXIS_COUNT];
  float plane_scale = 0.2f;
  float distance = 1.3f;

  for (uint8_t i = 0; i < GIZMO_AXIS_COUNT; i++) {
    plane[i] = rem_new_mesh();

    color plane_color;
    glm_vec4_copy((float *)gizmo_handle_color[3 + i], plane_color);

    gizmo_create_mesh(plane[i], &prim_plane, manager, plane_color);

    vertex_attribute_set_position_add(&plane[i]->topology.base.attribute,
                                      (vec3){distance, 0.0f, distance});

    mesh_topology_base_update_buffer(&plane[i]->topology.base);

    mesh_set_scale(plane[i], (vec3){plane_scale, plane_scale, plane_scale});
    mesh_set_rotation(plane[i], (vec3){
                                    (i == 2) * -90.0f,
                                    0.0f,
                                    (i == 0) * 90.0f,
                                });

    mesh_ref_list_insert(visual_list, plane[i]);
    mesh_ref_list_insert(interactive_list, plane[i]);
  }

  // TODO : why is destroy commented ?
  // primitive_destroy(&prim_plane);
}
