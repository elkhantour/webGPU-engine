#ifndef _CAMERA_RAYCAST_HIT_LIST_H_
#define _CAMERA_RAYCAST_HIT_LIST_H_

#include <stddef.h>

#include "runtime/mesh/core.h"
#include "runtime/mesh/mesh.h"

typedef enum {
  CameraRaycastHitListStatus_Success,
  CameraRaycastHitListStatus_AllocFail,
  CameraRaycastHitListStatus_UndefError,
} CameraRaycastHitListStatus;

#define CAMERA_RAYCAST_HIT_LIST_MAX_HIT 128

typedef struct {
  Mesh *mesh;
  float distance;
} CameraRaycastHit;

typedef DYNAMIC_LIST(CameraRaycastHit) CameraRaycastHitList;

CameraRaycastHitListStatus
camera_raycast_hit_list_create(CameraRaycastHitList *, size_t);
void camera_raycast_hit_list_empty(CameraRaycastHitList *);
void camera_raycast_hit_list_sort(CameraRaycastHitList *);

#endif
