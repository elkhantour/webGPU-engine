#ifndef _MESH_CORE_H_
#define _MESH_CORE_H_

#include <cglm/types.h>
#include <stddef.h>
#include <stdint.h>

#include "backend/mesh_config.h"
#include "backend/registry.h"
#include "runtime/geometry/vertex/attribute.h"
#include "runtime/geometry/vertex/index.h"
#include "runtime/geometry/vertex/vertex.h"
#include "runtime/primitive/core.h"
#include "runtime/primitive/primitive.h"
#include "runtime/shader/core.h"
#include "runtime/shader/shader.h"
#include "topology/base.h"
#include "topology/boundbox.h"
#include "topology/core.h"
#include "topology/topology.h"
#include "topology/wireframe.h"
#include "ubo.h"
#include "utils/defines.h"
#include "utils/dyli.h"
#include "utils/name.h"
#include "webgpu/webgpu.h"

enum {
  MESH_CHILD_COUNT = 6,
  MESH_NAME_MAX_COUNT = 64,
};

#define MESH_INDEX_FORMAT WGPUIndexFormat_Uint32
#define MESH_PROBE_NONE UINT32_MAX

typedef struct Mesh Mesh;

typedef enum {
  MeshStatus_Success,
  MeshStatus_AllocFail,
  MeshStatus_InvalidShaderIndex,
  MeshStatus_AlreadyCreated,
  MeshStatus_UndefError,
} MeshStatus;

typedef DYNAMIC_LIST(struct Mesh *) MeshRefList;

// Builder Pattern | Descriptor Pattern
typedef struct {
  VertexAttribute vertex;
  VertexIndex index;
  const char *name;
} MeshCreateDescriptor;

typedef struct {
  Primitive *primitive;
  const char *name;
} MeshCreatePrimitiveDescriptor;

typedef void (*mesh_get_transform_attribute)(Mesh *, vec3);

/*
  Material slots: which shared material each draw mode uses. Pipelines without
  per-mesh data (solid, shadow, stencil, outline) are drawn by their bucket
  alone, and reflection reuses the Texture slot.
*/
typedef enum {
  MeshMaterial_Undefined = UINT32_MAX,
  MeshMaterial_Texture = 0, // pbr, glass, unlit... (+ reflection)
  MeshMaterial_Wireframe,   // line colour / thickness
  MeshMaterial_COUNT,
} MeshMaterialSlot;

// DELETEME: kept so older call sites compile, see mesh_shader()
typedef enum {
  MeshShaderType_Texture,
  MeshShaderType_Shadow,
  MeshShaderType_Reflection,
  MeshShaderType_Solid,
  MeshShaderType_Wireframe,
  MeshShaderType_Outline,
  MeshShaderType_Stencil,
  MeshShaderType_COUNT,
} MeshShaderType;

// Core
struct Mesh {

  reg_id_t id;
  name_t name;
  RendererMeshConfig render_config;

  // transforms
  mat4 model;
  vec3 position;
  vec3 scale;
  vec3 rotation_euler;
  versor rotation_quat;

  // reflection assigned to this mesh, written into its MeshUniform
  uint32_t probe_reflection_probe; // MESH_PROBE_NONE = none
  uint32_t probe_reflection_plane; // MESH_PROBE_NONE = none

  // entry in the engine mesh pool: world, bounds, probe / plane on the GPU
  MeshUBOSlot ubo;

  // vertex data & buffer topology
  struct mesh_topology {
    MeshTopologyBase base;
    MeshTopologyWireframe wireframe;
    MeshTopologyBoundbox boundbox;
    MeshTopology override;
  } topology;

  // shared, owned by the engine MaterialManager (never freed by the mesh)
  const struct Material *material[MeshMaterial_COUNT];

  // TRANSITIONAL: legacy texture shader for pipelines without a material type
  // yet (unlit, billboard, editor meshes...). Used when material[Texture] is
  // NULL.
  Shader *shader;

  // hierarchy
  Mesh *parent;
  MeshRefList children;
};

EXTERN_C_BEGIN

// constructor
void mesh_create(Mesh *, const MeshCreateDescriptor *);
void mesh_create_primitive(Mesh *, const MeshCreatePrimitiveDescriptor *);
void mesh_destroy(Mesh *);

// hierarchy
void mesh_set_parent(Mesh *, Mesh *);
DynamicListStatus mesh_child_add(Mesh *, Mesh *);
DynamicListStatus mesh_child_remove(Mesh *, Mesh *);
Mesh *mesh_child_new(Mesh *);

// topology
typedef MeshTopology (*mesh_get_topology_callback)(Mesh *);
typedef int (*mesh_topology_create_callback)(MeshTopology *, MeshTopology *);

// accessor

/**
   Retireve the mesh children address at the given index from the mesh children
   list
 */
static inline Mesh *mesh_child_get_by_id(Mesh *mesh, size_t index) {
  return mesh->children.entries[index];
}

/**
   Return Mesh Base Vertex
 */
static inline MeshTopology mesh_topology_base(Mesh *mesh) {
  return mesh_topology_base_vertex(&mesh->topology.base);
}

/**
   Return Mesh Wireframe Vertex
 */
static inline MeshTopology mesh_topology_wireframe(Mesh *mesh) {
  return mesh_topology_wireframe_vertex(&mesh->topology.wireframe);
}

/**
   Return Mesh Boundbox Vertex
 */
static inline MeshTopology mesh_topology_boundbox(Mesh *mesh) {
  return mesh_topology_boundbox_vertex(&mesh->topology.boundbox);
}

/**
   Override topology is primarily used for fixed mesh during the scene build and
   draw phase and will be the targeted topology for whatever render mode
   (solid/wireframe/texture)
 */
static inline MeshTopology mesh_topology_override(Mesh *mesh) {
  return mesh->topology.override;
}

/**
   Define the override topology.
 */
static inline void mesh_topology_set_override(Mesh *mesh,
                                              const MeshTopology topology) {
  mesh->topology.override = topology;
}

static inline void mesh_get_position(Mesh *mesh, vec3 dest) {
  glm_vec3_copy(mesh->position, dest);
}

static inline void mesh_get_scale(Mesh *mesh, vec3 dest) {
  glm_vec3_copy(mesh->scale, dest);
}

static inline void mesh_get_rotation_euler(Mesh *mesh, vec3 dest) {
  glm_vec3_copy(mesh->rotation_euler, dest);
}

static inline const char *mesh_get_name(Mesh *mesh) { return mesh->name; }

static inline void mesh_set_name(Mesh *mesh, const char *src) {
  name_copy(src, mesh->name);
}

static inline void mesh_set_render_config(Mesh *mesh,
                                          const RendererMeshConfig *config) {
  mesh->render_config = *config;
}

static inline bool mesh_set_flags(Mesh *mesh, const RendererMeshFlag flags) {
  if (mesh->render_config.flags == flags)
    return false;
  mesh->render_config.flags = flags;
  return true;
}

static inline bool mesh_add_flags(Mesh *mesh, const RendererMeshFlag flags) {
  return mesh_set_flags(mesh,
                        (RendererMeshFlag)(mesh->render_config.flags | flags));
}

static inline bool mesh_remove_flags(Mesh *mesh, const RendererMeshFlag flags) {
  return mesh_set_flags(mesh,
                        (RendererMeshFlag)(mesh->render_config.flags & ~flags));
}

EXTERN_C_END

#endif
