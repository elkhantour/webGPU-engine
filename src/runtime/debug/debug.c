#include "debug.h"

#include "runtime/geometry/line/line.h" // LINE_THICKNESS_BASE
#include "runtime/material/material.h"
#include "runtime/material/uniform.h"
#include "runtime/mesh/ref_list.h"

void debug_manager_init(DebugManager *debug, MaterialManager *materials) {

  debug->materials = materials;

  for (DebugObject i = 0; i < DEBUG_OBJECT_COUNT; i++)
    mesh_ref_list_create(&debug->objects[i], MESH_REF_LIST_CAPACITY);

  // one material for every ray (replaces the old per-shader uniform write)
  debug->ray_material = material_new(debug->materials, Material_Wireframe,
                                     &(WireframeMaterialUniform){
                                         .color = {0.0f, 1.0f, 0.0f, 1.0f},
                                         .thickness = LINE_THICKNESS_BASE,
                                     });
}

void debug_manager_destroy(DebugManager *debug) {

  for (DebugObject i = 0; i < DEBUG_OBJECT_COUNT; i++)
    mesh_ref_list_free(&debug->objects[i]);

  material_remove(debug->materials, debug->ray_material);
  debug->ray_material = NULL;
}
