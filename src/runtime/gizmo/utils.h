#ifndef _GIZMO_UTILS_H_
#define _GIZMO_UTILS_H_

#include <cglm/types.h>
#include <webgpu/webgpu.h>

#include "gizmo.h"
#include "runtime/material/manager.h"
#include "runtime/material/material.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/list.h"
#include "runtime/mesh/mesh.h"
#include "utils/color.h"

void gizmo_create_mesh(Mesh *, Primitive *, MaterialManager *, const color);

void gizmo_create_handles(MeshRefList *, MeshRefList *, MaterialManager *,
                          const char *, vec3 );

void gizmo_origin(Gizmo *, vec3 *);

#endif
