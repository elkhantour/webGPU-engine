#include "vec3_list.h"

#include "utils/dyli.h"

DynamicListStatus vec3_list_create(Vec3List *list, size_t capacity) {
  return DYLI_CREATE(list, capacity, sizeof(vec3), "Vector 3 list");
}

DynamicListStatus vec3_list_insert(Vec3List *list, vec3 entry) {
  return DYLI_INSERT(list, (void *)entry, 1);
}

DynamicListStatus vec3_list_empty(Vec3List *list) { return DYLI_EMPTY(list); }

void vec3_list_destroy(Vec3List *list) {}
