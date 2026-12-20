#ifndef _HELPER_GRID_H_
#define _HELPER_GRID_H_

#include <webgpu/webgpu.h>

#include "runtime/material/manager.h"
#include "runtime/material/uniform.h"
#include "runtime/mesh/mesh.h"

void helper_grid_create(Mesh *, MaterialManager *, const GridMaterialUniform *);

#endif
