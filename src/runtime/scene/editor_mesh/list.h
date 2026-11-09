#ifndef _SCENE_EDTIOR_OBJECT_LIST_H_
#define _SCENE_EDTIOR_OBJECT_LIST_H_

#include <stddef.h>

#include "backend/registry.h"
#include "runtime/scene/core.h"
#include "runtime/scene/scene.h"
#include "utils/dyli.h"
#include "utils/name.h"

/*
  GIZMO LIST
  Gizmos' scene entities (meshes) are spearated from their data (primary
  struct). As a result gizmos meshes and data are gathered under the
  GizmoList struct.

      Mesh Pool
     .----------.
     |  Mesh 1  | -----------.
     |----------|            |      Gizmo List
     |  Mesh 2  | -----------|   .-------------.
     |----------|            '-> |  meshes [*] |
     |  Mesh n  |                |  count 2   |
     '----------'                |  -          |
                             .-> |  target *   |
      Gizmo Pool            |    '-------------'
     .-----------.          |
     | Camera 1  | ---------'
     |-----------|
     | Camera n  |
     '-----------'

 */

/* === SEM LIST === */

static inline DynamicListStatus sem_list_create(SceneEditorMeshList *, size_t,
                                                const char *,
                                                const RegEntryType);
static inline SceneEditorMesh *sem_list_insert(SceneEditorMeshList *,
                                               SceneEditorMesh *);
static inline SceneEditorMesh *sem_list_new_entry(SceneEditorMeshList *);
static inline DynamicListStatus sem_list_remove(SceneEditorMeshList *,
                                                SceneEditorMesh *);
static inline DynamicListStatus sem_list_destroy(SceneEditorMeshList *);

static inline const char *sem_list_get_name(SceneEditorMeshList *list) {
  return list->name;
}

static inline void sem_list_set_name(SceneEditorMeshList *list,
                                     const char *name) {
  name_copy(name, list->name);
}

DynamicListStatus sem_list_create(SceneEditorMeshList *list, size_t capacity,
                                  const char *name, const RegEntryType type) {

  list->id = reg_register(list, type);
  sem_list_set_name(list, name == 0 ? "Scene Editor Mesh List" : name);

  return DYLI_CREATE(list, capacity, sizeof(SceneEditorMesh),
                     "Scene Editor Mesh list");
}

SceneEditorMesh *sem_list_insert(SceneEditorMeshList *list,
                                 SceneEditorMesh *entry) {

  if (DYLI_INSERT(list, (void *)entry, 1) != DynamicListStatus_Success)
    return NULL;

  return entry;
}

SceneEditorMesh *sem_list_new_entry(SceneEditorMeshList *list) {

  SceneEditorMesh *entry = (SceneEditorMesh *)DYLI_NEW_ENTRY(list);

  if (entry)
    entry->id = reg_register(entry, RegEntryType_SceneEditorMesh);

  return entry;
}

DynamicListStatus sem_list_remove(SceneEditorMeshList *list,
                                  SceneEditorMesh *entry) {
  return DYLI_REMOVE(list, (void *)entry);
}

DynamicListStatus sem_list_destroy(SceneEditorMeshList *list) {
  return DYLI_FREE(list);
}

static inline SceneEditorMesh *sem_list_get_origin(SceneEditorMeshList *list) {
  return &list->entries[SEM_LIST_ORIGIN_INDEX];
}

/* === SEM LIST ARRAY === */

static inline DynamicListStatus
sem_list_array_create(SceneEditorMeshListArray *array, size_t capacity) {
  return DYLI_CREATE(array, capacity, sizeof(SceneEditorMeshList),
                     "Scene Editor Mesh List Array");
}

static inline SceneEditorMeshList *
sem_list_array_new_entry(SceneEditorMeshListArray *array,
                         const RegEntryType type) {

  SceneEditorMeshList *list = (SceneEditorMeshList *)DYLI_NEW_ENTRY(array);
  return list;
}

static inline DynamicListStatus
sem_list_array_remove(SceneEditorMeshListArray *array,
                      SceneEditorMeshList *entry) {
  return DYLI_REMOVE(array, (void *)entry);
}

static inline DynamicListStatus
sem_list_array_destroy(SceneEditorMeshListArray *array) {
  return DYLI_FREE(array);
}

#endif
