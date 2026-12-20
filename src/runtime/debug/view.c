#include "view.h"

#include <cglm/types.h>
#include <cglm/vec3.h>
#include <stddef.h>

#include "backend/pipeline/render.h"
#include "backend/resource_manager.h"
#include "backend/shaders/shaders.h"
#include "runtime/mesh/list.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/ref_list.h"
#include "runtime/mesh/transform.h"
#include "runtime/mesh/uniform.h"
#include "runtime/primitive/plane.h"
#include "runtime/primitive/primitive.h"
#include "runtime/texture/texture.h"

static void debug_view_compute_position(const MeshRefList *, vec3);

void debug_view_create(DebugManager *debug, const WGPUTextureView view,
                       const Viewport *viewport) {

  // create view mesh
  Mesh *mesh = rem_new_mesh();

  Primitive plane = primitive_plane();

  mesh_create_primitive(mesh, &(MeshCreatePrimitiveDescriptor){
                                  .primitive = &plane,
                                  .name = "Debug view",
                              });

  // set view texture
  // FIXME: needs a Screen material (RenderPipelineType_Screen) taking `view`
  // as its texture, then mesh_set_material(mesh, MeshMaterial_Texture, ...)
  (void)view;

  // 16:9 plane, corrected by the viewport aspect ratio
  float ratio =
      ((float)viewport->width / (float)viewport->height) * 9.0f / 16.0f;
  vec3 scale = {1.0f, 1.0f, ratio};
  glm_vec3_scale(scale, 0.3f, scale);
  mesh_set_scale(mesh, scale);

  // next free slot in the grid of views
  vec3 new_position;
  debug_view_compute_position(&debug->objects[DebugObject_View], new_position);
  mesh_set_position(mesh, new_position);

  mesh_ref_list_insert(&debug->objects[DebugObject_View], mesh);
}

void debug_view_compute_position(const MeshRefList *views, vec3 result) {

  float init_offset = 0.8f;
  float col = -init_offset;
  float row = init_offset;

  for (size_t v = 0; v < views->count; v++) {
    col += VIEW_MARGIN / 100.0f + views->entries[v]->scale[0];

    // skip to new line
    if (col >= init_offset) {
      col = -init_offset;
      row -= VIEW_MARGIN / 100.0f + views->entries[v]->scale[1];
    }
  }

  result[0] = col;
  result[1] = 0.0f; // was never set: random height
  result[2] = row;
}
