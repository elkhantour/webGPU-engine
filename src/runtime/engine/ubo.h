#ifndef _ENGINE_UBO_H_
#define _ENGINE_UBO_H_

#include "backend/ubo.h"
#include "runtime/light/list.h"
#include "runtime/light/uniform.h"
#include "runtime/mesh/ubo.h"
#include "runtime/probe/probe.h"
#include "runtime/scene/environment/environment.h"
#include "runtime/view/uniform.h"

// clang-format off
// Uniform: one entry per rendered view (main view, light, probe face)
#define VIEW_UBO_LIST(_, P)                                                  \
    _(P, View,            ViewUniform,             256,  Uniform)

// Uniform: one entry per scene
#define ENVIRONMENT_UBO_LIST(_, P)                                           \
    _(P, LightList,       LightListUniform,          4,  Uniform)            \
    _(P, ProbeList,       ProbeListUniform,          4,  Uniform)            \
    _(P, Environment,     SceneEnvironmentUniform,   4,  Uniform)

// Storage: one entry per mesh in a scene, indexed by InstanceRef.mesh
#define MESH_UBO_LIST(_, P)                                                  \
    _(P, Mesh,            MeshUniform,            4096,  Storage)
// clang-format on

UBO_DECLARE_TYPES(ViewUBO, VIEW_UBO_LIST);
UBO_DECLARE_TYPES(MeshUBO, MESH_UBO_LIST);
UBO_DECLARE_TYPES(EnvironmentUBO, ENVIRONMENT_UBO_LIST);

// GPU pools owned by the engine, shared by every scene. Scene objects only
// keep the ids returned by engine_new_*. Materials: runtime/material.
typedef struct {
  UBO *view;
  UBO *environment;
  UBO *mesh;
} EngineUBO;

typedef struct Engine Engine;

EXTERN_C_BEGIN

void engine_ubo_init(EngineUBO *);
void engine_ubo_destroy(EngineUBO *);
void engine_ubo_draw_callback(void *); // data: EngineUBO *

// returns UBO_INDEX_UNFOUND when the list is full
ubo_id_t engine_new_view(Engine *, ViewUBOType, const void *uniform);
UBOStatus engine_update_view(Engine *, ViewUBOType, ubo_id_t,
                             const void *uniform);
void engine_remove_view(Engine *, ViewUBOType, ubo_id_t);

ubo_id_t engine_new_environment(Engine *, EnvironmentUBOType,
                                const void *uniform);
UBOStatus engine_update_environment(Engine *, EnvironmentUBOType, ubo_id_t,
                                    const void *uniform);
void engine_remove_environment(Engine *, EnvironmentUBOType, ubo_id_t);

EXTERN_C_END

#endif
