#ifndef _MESH_REF_LIST_H_
#define _MESH_REF_LIST_H_
#include <cglm/types.h>
#include <stddef.h>

#include "mesh.h"
#include "utils/dyli.h"

#define MESH_REF_LIST_UNFOUND_ENTRY SIZE_MAX

enum {
  MESH_REF_LIST_CAPACITY = 24,
  MESH_REF_LIST_ARRAY_CAPACITY = 6,
};

typedef STATIC_LIST(MeshRefList *, MESH_REF_LIST_CAPACITY) MeshRefListArray;

EXTERN_C_BEGIN

// === Mesh Ref List ===

// creators
DynamicListStatus mesh_ref_list_create(MeshRefList *, const size_t);
Mesh *mesh_ref_list_insert(MeshRefList *, Mesh *);
Mesh *mesh_ref_list_new_entry(MeshRefList *);

// destructors
DynamicListStatus mesh_ref_list_remove(MeshRefList *, Mesh *);
DynamicListStatus mesh_ref_list_remove_at_index(MeshRefList *, size_t);
void mesh_ref_list_empty(MeshRefList *);
void mesh_ref_list_free(MeshRefList *);
Mesh *mesh_ref_list_find_by_name(const MeshRefList *, const char *);

// transferts
MeshStatus mesh_ref_list_append(const MeshRefList *, MeshRefList *,
                                MeshRefList *);
MeshStatus mesh_ref_list_replace(const MeshRefList *, MeshRefList *);
MeshStatus mesh_ref_list_create_and_copy(const MeshRefList *, MeshRefList *);

// utils
Mesh *mesh_ref_list_find(const MeshRefList *, const Mesh *, size_t *);

// debug
void mesh_ref_list_print(MeshRefList *);

void mesh_ref_list_average_position(MeshRefList *, vec3 *);

// === Mesh Ref List Array ===
StaticListStatus mesh_ref_list_array_create(MeshRefListArray *);
StaticListStatus mesh_ref_list_array_insert(MeshRefListArray *, MeshRefList *);
StaticListStatus mesh_ref_list_array_copy(const MeshRefListArray *,
                                          MeshRefListArray *);
StaticListStatus mesh_ref_list_array_destroy(MeshRefListArray *);

EXTERN_C_END
#endif
