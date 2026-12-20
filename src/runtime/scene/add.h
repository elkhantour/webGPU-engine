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
   The scene only holds CPU data: these functions take a slot in the right
   list and create the object. GPU data (UBO entries, uploads, shadow maps)
   and helpers are the engine's job (engine/light.c, engine/probe.c...).
   Each function returns the new object, or NULL when its list is full.
 */

/* === Lights === */
PointLight *scene_add_point_light(Scene *, PointLightDescriptor *);
SpotLight *scene_add_spot_light(Scene *, SpotLightDescriptor *);
SunLight *scene_add_sun_light(Scene *, SunLightDescriptor *);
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
