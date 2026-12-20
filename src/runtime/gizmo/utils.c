#include "utils.h"

#include <cglm/vec3.h>
#include <stddef.h>

#include "./gizmo.h"
#include "backend/resource_manager.h"
#include "backend/shaders/shaders.h"
#include "backend/ubo.h"
#include "resources/loader/mbin.h"
#include "runtime/engine/ubo.h"
#include "runtime/material/manager.h"
#include "runtime/material/material.h"
#include "runtime/material/uniform.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/list.h"
#include "runtime/mesh/material.h"
#include "runtime/mesh/ref_list.h"
#include "runtime/mesh/transform.h"
#include "runtime/mesh/ubo.h"
#include "backend/pipeline/render.h"
#include "runtime/primitive/primitive.h"
#include "utils/color.h"
#include "webgpu/webgpu.h"

/**
   Create a gizmo transform mesh with the solid pipeline and the other relative
   pipeline settings (no depth write).

   Used to generate each gizmo handles.
 */
void gizmo_create_mesh(Mesh *mesh, Primitive *primitive,
                       MaterialManager *manager, const color col) {

  // init mesh
  mesh_create_primitive(mesh, &(MeshCreatePrimitiveDescriptor){
                                  .primitive = primitive,
                                  .name = "Gizmo",
                              });

  UnlitMaterialUniform uniform = {.fixed_scale = GIZMO_SIZE};
  glm_vec4_copy((float *)col, uniform.color);
  const Material *mat = material_new(manager, Material_Unlit_Stencil, (void *)&uniform);
  mesh_set_material(mesh, MeshMaterial_Texture, mat);

  // scale gizmo (cpu side as well, so the hitbox are correct dimension)
  mesh_set_scale(mesh, (vec3){GIZMO_SIZE, GIZMO_SIZE, GIZMO_SIZE});
}

/**
   Load the transform gizmom meshbinary and automate the shader/ color and angle
   process.
 */
void gizmo_create_handles(MeshRefList *visual_list,
                          MeshRefList *interactive_list,
                          MaterialManager *manager, const char *mbin_path,
                          vec3 offset) {

  // init gizmo reference list
  const size_t gizmo_mesh_count = 3;

  if (interactive_list->capacity == 0)
    mesh_ref_list_create(interactive_list, gizmo_mesh_count);

  if (visual_list->capacity == 0)
    mesh_ref_list_create(visual_list, gizmo_mesh_count);

  // load arrow mesh binary
  Primitive mesh_primitive;
  loader_mbin_load_primitive(&(MBINLoadPrimitiveDescriptor){
      .path = mbin_path,
      .primitive = &mesh_primitive,
  });

  // create new mesh in mesh ref list in order: x, y ,z
  for (size_t i = 0; i < gizmo_mesh_count; i++) {
    Mesh *mesh = rem_new_mesh();

    gizmo_create_mesh(mesh, &mesh_primitive, manager, gizmo_handle_color[i]);

    vertex_attribute_set_position_add(&mesh->topology.base.attribute, offset);

    mesh_topology_base_update_buffer(&mesh->topology.base);

    mesh_set_rotation(mesh, (vec3){
                                (i == 2) * 90.0f,
                                0.0f,
                                (i == 0) * -90.0f,
                            });

    // update gizmo ref list
    mesh_ref_list_insert(visual_list, mesh);
    // add to interactive list
    mesh_ref_list_insert(interactive_list, mesh);
  }

  primitive_destroy(&mesh_primitive);
}

void gizmo_origin(Gizmo *gizmo, vec3 *position) {
  glm_vec3_copy(gizmo->handles[gizmo->mode].entries[0]->position, *position);
}
