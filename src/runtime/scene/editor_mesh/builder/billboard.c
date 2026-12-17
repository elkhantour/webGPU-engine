#include "billboard.h"

#include <stdbool.h>
#include <stdint.h>

#include "backend/shaders/core.h"
#include "runtime/geometry/vertex/attribute.h"
#include "runtime/mesh/core.h"
#include "runtime/mesh/material.h"
#include "runtime/mesh/transform.h"
#include "runtime/pipeline/render.h"
#include "runtime/primitive/core.h"
#include "runtime/primitive/plane.h"
#include "runtime/shader/core.h"
#include "runtime/shader/update.h"
#include "runtime/texture/core.h"
#include "runtime/texture/create.h"
#include "webgpu/webgpu.h"

/**
   Create a plane mesh with a billboard material. The icon is picked by the uvs,
   so every icon of the same atlas shares the material (and a batch).
 */
void sem_create_billboard(Mesh *mesh,
                          const SEMCreateBillboardDescriptor *desc) {

  // create plane
  Primitive plane = primitive_plane();

  {
    const vertex_uv new_uv[4] = {
        {desc->uv0[0], desc->uv1[1]},
        {desc->uv1[0], desc->uv1[1]},
        {desc->uv1[0], desc->uv0[1]},
        {desc->uv0[0], desc->uv0[1]},
    };

    for (uint8_t i = 0; i < 4; i++)
      vertex_attribute_set_uv_at_index(&plane.vertex, new_uv[i], i);
  }

  mesh_create_primitive(mesh, &(MeshCreatePrimitiveDescriptor){
                                  .primitive = &plane,
                                  .name = "SEM Billboard",
                              });

  mesh_set_material(mesh, MeshMaterial_Texture, desc->material);

  // set mesh position to light position
  mesh_set_position(mesh, *desc->position);

  // scale down gizmo
  mesh_set_scale(mesh, *desc->scale);
}
