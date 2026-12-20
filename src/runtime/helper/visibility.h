#ifndef _HELPER_VISIBILITY_H_
#define _HELPER_VISIBILITY_H_

#include <stdbool.h>
#include <stddef.h>

#include "backend/registry.h"
#include "backend/renderer/renderer.h"
#include "runtime/helper/helper.h"
#include "runtime/scene/scene.h"

EXTERN_C_BEGIN

/*
  Show or hide every helper whose type is in `types` (e.g. all lights).
  Separate header: it routes meshes, so it is the only helper file that needs
  the Scene (the scene never includes helpers).
*/
void helper_manager_set_visibility(HelperManager *, Scene *, Renderer *,
                                   const RegEntryType *types, size_t count,
                                   bool visible);

EXTERN_C_END

#endif
