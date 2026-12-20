#ifndef _SCENE_ADD_H_
#define _SCENE_ADD_H_

#include "scene.h"
#include "runtime/camera/camera.h"
#include "runtime/light/light.h"
#include "runtime/light/list.h"
#include "runtime/mesh/mesh.h"
#include "runtime/probe/reflection/grid.h"
#include "runtime/probe/reflection/plane.h"

/**
   Key methods to add, remove, hide or show an item in the scene. Below are some
   key semantic precisions:

   .---------------------------------------------------------------------.
   |                ADD               |              REMOVE              |
   |---------------------------------------------------------------------|
   |   Add and Remove functions basically mounts, unmounts the mesh      |
   |   from the scene. Meaning they build the mesh shader internally     |
   |   and show it visually by adding it to the pipeline list.           |
   |   Those 2 functions should only be used for first and last instan-  |
   |   tiation of the mesh.                                              |
   |                                                                     |
   |   .------------ ⚙ ------------.    .------------ ◉ -------------.  |
   |   |    BUILD    |   UNBUILD    |    |     SHOW    |     HIDE     |  |
   |   |----------------------------|    |----------------------------|  |
   |   | Build and Unbuild function | => | Show and Hide functions    |  |
   |   | only handle the mesh       | => | operate at a visual level  |  |
   |   | internal binding. It does  | => | only. They only pop or push|  |
   |   | not visually add the mesh  | => | the mesh from the pipeline |  |
   |   | to the scene pipeline.     | => | array. However it's        |  |
   |   | Building only "prepares"   | => | important to make sure the |  |
   |   | the mesh for the drawcall. |    | mesh is Built priorly.     |  |
   |   '----------------------------'    '----------------------------'  |
   '---------------------------------------------------------------------'

   The scene only creates its objects (and their GPU data). It knows nothing
   about helpers: the engine creates those (see engine_add_*).
   Each function returns the new object, or NULL when its list is full.
 */

/* === Lights === */
PointLight *scene_add_point_light(Scene *, PointLightDescriptor *,
                                  const LightCreateFlag);
SpotLight *scene_add_spot_light(Scene *, SpotLightDescriptor *,
                                const LightCreateFlag);
SunLight *scene_add_sun_light(Scene *, SunLightDescriptor *,
                              const LightCreateFlag);
AmbientLight *scene_add_ambient_light(Scene *, AmbientLightDescriptor *);

/* === Probes === */
ProbeReflectionGrid *
scene_add_probe_reflection_grid(Scene *, ProbeReflectionGridDescriptor *);
ProbeReflectionPlane *
scene_add_probe_reflection_plane(Scene *, ProbeReflectionPlaneDescriptor *);

/* === Cameras === */
Camera *scene_add_camera(Scene *, const CameraCreateDescriptor *);

/* === Meshes === */
SceneStatus scene_add_mesh(Scene *, Mesh *, const char *);
void scene_add_mesh_ref_list(Scene *, MeshRefList *, const char *);

void scene_remove_mesh(Scene *, Mesh *);
void scene_remove_mesh_ref_list(Scene *, MeshRefList *);

#endif
