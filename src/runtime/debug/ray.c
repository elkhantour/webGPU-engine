#include "ray.h"

#include "backend/resource_manager.h"
#include "runtime/geometry/line/line.h"
#include "runtime/mesh/material.h"
#include "runtime/mesh/ref_list.h"

void debug_ray_create(DebugManager *debug, Mesh **line) {

  *line = rem_new_mesh();

  // vertex / index storage for the segments added by debug_ray_add_point
  line_create(*line, &(LineCreateDescriptor){
                         .name = "Debug line mesh",
                     });

  // shared green wireframe (pipeline + params come from the material)
  mesh_set_material(*line, MeshMaterial_Texture, debug->ray_material);
}

void debug_ray_add_point(Mesh *line, vec3 origin, vec3 target, color color) {

  line_add_point(origin, target, color, &line->topology.base.attribute,
                 &line->topology.base.index);
}

void debug_ray_build(DebugManager *debug, Mesh *line) {

  line_update_buffer(line);
  mesh_ref_list_insert(&debug->objects[DebugObject_Ray], line);
}
