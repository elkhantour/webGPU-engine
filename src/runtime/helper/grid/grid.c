#include "grid.h"
#include "backend/shaders/include/bind_layouts.h"

#include <cglm/types.h>

#include "backend/shaders/shaders.h"
#include "runtime/material/manager.h"
#include "runtime/material/uniform.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/material.h"
#include "runtime/mesh/transform.h"
#include "backend/pipeline/render.h"
#include "runtime/primitive/primitive.h"
#include "runtime/primitive/plane.h"

void helper_grid_create(Mesh *mesh, MaterialManager *manager,
                        const GridMaterialUniform *uniform) {

  Primitive plane = primitive_plane();

  mesh_create_primitive(mesh, &(MeshCreatePrimitiveDescriptor){
                                  .name = "grid",
                                  .primitive = &plane,
                              });

  mesh_set_scale(mesh, (vec3){
                           uniform->size,
                           uniform->size,
                           uniform->size,
                       });

  const Material *grid_material = material_new(manager, Material_Grid, uniform);

  mesh_set_material(mesh, MeshMaterial_Texture, grid_material);
}
