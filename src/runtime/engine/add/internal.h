#ifndef _ENGINE_ADD_INTERNAL_H_
#define _ENGINE_ADD_INTERNAL_H_

#include "../engine.h"
#include "runtime/helper/add.h"
#include "runtime/helper/helper.h"

// view info every helper needs, plus the target index in its own list
HelperAddDescriptor engine_helper_desc(Engine *, size_t target_index);

// route the helper meshes, register them for selection, add it to the tree
void engine_add_helper(Engine *, Helper *);

#endif
