#include "wireframe.h"

#include <string.h>

#include "backend/shaders/shaders.h"
#include "backend/shaders/include/bind_layouts.h"
#include "runtime/engine/material.h"
#include "runtime/geometry/line/line.h"
#include "runtime/material/manager.h"
#include "runtime/material/material.h"
#include "runtime/material/uniform.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/material.h"
#include "runtime/mesh/topology/topology.h"
#include "runtime/mesh/topology/wireframe.h"
#include "backend/pipeline/render.h"

/**
   Setup a wireframe mesh with the given vertex/index attributes and color.
   Since gizmo is part of the Fixed pipeline. It's necessary to :
   1. call mesh wireframe topology manually
   2. set override topology wireframe

   For the casual pipeline ('lit' and 'unlit' meshes), the wireframe is
   automatically handled during the scene build scene.
   However since here gizmo are part of the fixed pipeline, it's the developer
   responsibility to handle the wireframe generation as well as the overriden
   topology/shader to be rendered all the time.
 */
void helper_create_wireframe(Mesh *mesh,
                             const HelperCreateWireframeDescriptor *desc) {

  // create mesh from vertex/index attributes
  mesh_create(mesh, &(MeshCreateDescriptor){
                        .index = *desc->index,
                        .vertex = *desc->vertex,
                        .name = desc->name,
                    });

  // generate wirerfame topology
  MeshTopology base_topo = mesh_topology_base(mesh);
  MeshTopologyWireframe *wireframe_topo = &mesh->topology.wireframe;
  mesh_topology_wireframe_create(&base_topo, wireframe_topo);

  mesh_set_material(mesh, MeshMaterial_Texture, desc->material);

  // set override topology and shader as wireframe
  mesh_topology_set_override(mesh, mesh_topology_wireframe(mesh));
}

/*
  Generic highlight for all helper wireframes: swap to the cached Selected
  material, then restore the item's own material on deselect. Nothing is
  created or written to the GPU, only the mesh's material pointer changes.
 */
void helper_wireframe_select_callback(HelperHighlightCallback *desc) {

  HelperItem *item = desc->item;
  const Material *current = mesh_material(item->mesh, MeshMaterial_Texture);
  const Material *selected = desc->materials[HelperMaterial_Wireframe_Selected];

  if (current == selected)
    return; // already selected

  item->base_material = current;
  engine_mesh_set_material(desc->engine, item->mesh, MeshMaterial_Texture,
                           selected);
}

void helper_wireframe_deselect_callback(HelperHighlightCallback *desc) {

  HelperItem *item = desc->item;
  if (!item->base_material)
    return; // never selected

  engine_mesh_set_material(desc->engine, item->mesh, MeshMaterial_Texture,
                           item->base_material);
  item->base_material = NULL;
}
