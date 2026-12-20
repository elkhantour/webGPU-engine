#ifndef _MESH_TOPOLOGY_H_
#define _MESH_TOPOLOGY_H_

#include "runtime/geometry/vertex/index.h"
#include "runtime/geometry/vertex/attribute.h"

typedef struct {
  VertexIndex *index;
  VertexAttribute *attribute;
} MeshTopology;

typedef enum {
  MeshTopologyType_Base,
  MeshTopologyType_Wireframe,
  MeshTopologyType_BoundingBox,
} MeshTopologyType;

#endif
