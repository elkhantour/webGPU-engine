module instance;
#include "include/bind_layouts.h"
import core.types;

// Instance bind group (see include/bind_layouts.h).
//   visible[instance_index] -> slot in `instances` (grouped per batch, filled
//                              by compute/frustum.slang)
//   instances[slot].mesh    -> entry in `meshes` (engine mesh pool)
// Each draw sets firstInstance to its batch start, so instance_index lands in
// its batch region.
[[vk::binding(INSTANCE_MESHES_BINDING,    INSTANCE_GROUP)]] public StructuredBuffer<MeshData>    meshes;
[[vk::binding(INSTANCE_VISIBLE_BINDING,   INSTANCE_GROUP)]] public StructuredBuffer<uint>        visible;
[[vk::binding(INSTANCE_INSTANCES_BINDING, INSTANCE_GROUP)]] public StructuredBuffer<InstanceRef> instances;

// SV_InstanceID (WGSL @builtin(instance_index), includes firstInstance)
//   -> slot of the instance drawn
public uint instance_slot(uint instance_id)
{
    return visible[instance_id];
}

public MeshData instance_mesh(uint instance_id)
{
    return meshes[instances[instance_slot(instance_id)].mesh];
}

public RenderObject instance_object(uint instance_id)
{
    RenderObject obj;
    obj.world_transform = instance_mesh(instance_id).world;
    return obj;
}

// Fragment shaders have no instance_index: pass instance_slot() from the
// vertex stage in a `nointerpolation uint` output, then call this.
public InstanceInfo instance_info(uint slot)
{
    InstanceRef ref = instances[slot];
    MeshData mesh   = meshes[ref.mesh];

    InstanceInfo info;
    info.probe_index = mesh.probe_index;
    info.plane_index = mesh.plane_index;
    info.material_id = ref.material;
    info._pad = 0;
    return info;
}
