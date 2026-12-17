module scene;
#include "include/bind_layouts.h"
import core.types;
__exported import bindings.instance;

// Scene bind group (see include/bind_layouts.h). Importing this module is all
// a world-space pass needs. Unused resources are dropped from the WGSL.
// Per-object data: instance_object(SV_InstanceID), re-exported from
// bindings.instance (group 1). The scene itself is group 0.
[[vk::binding(SCENE_VIEW_BINDING, SCENE_GROUP)]] public ConstantBuffer<View> uView;
