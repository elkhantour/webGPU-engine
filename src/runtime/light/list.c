#include "list.h"

#include "backend/logger.h"
#include "backend/resource_manager.h"
#include "backend/shadow_map/shadow_map.h"
#include "backend/ubo.h"
#include "light.h"
#include "utils/stli.h"
#include <stddef.h>

StaticListStatus light_list_create(LightList *list, size_t capacity) {

  STLI_CREATE(&list->point, sizeof(PointLight), "Point Light List ");
  STLI_CREATE(&list->spot, sizeof(SpotLight), "Spot Light List ");
  STLI_CREATE(&list->sun, sizeof(SunLight), "Sun Light List ");
  STLI_CREATE(&list->ambient, sizeof(AmbientLight), "Ambient Light List ");

  return StaticListStatus_Success;
}

#define LIGHT_LIST_NEW(Type, FuncName, List)                                   \
  Type *light_list_new_##FuncName(List *list) {                                \
                                                                               \
    Type *light = rem_new_##FuncName();                                        \
                                                                               \
    if (light == NULL)                                                         \
      return NULL;                                                             \
                                                                               \
    if (STLI_INSERT(list, (void *)&light) != StaticListStatus_Success)         \
      return NULL;                                                             \
                                                                               \
    return light;                                                              \
  }

#define LIGHT_LIST_INSERT(List, FuncName, Type)                                \
  StaticListStatus light_list_##FuncName##_insert(List *list, Type *light) {   \
    return STLI_INSERT(list, (void *)&light);                                  \
  }

#define LIGHT_LIST_REMOVE(List, FuncName, Type)                                \
  StaticListStatus light_list_##FuncName##_remove(List *list, Type *light) {   \
    return STLI_REMOVE(list, (void *)light, Label);                            \
  }

// clang-format off
LIGHT_LIST_NEW(PointLight,   point_light,   PointLightList     );
LIGHT_LIST_NEW(AmbientLight, ambient_light, AmbientLightList   );
LIGHT_LIST_NEW(SpotLight,    spot_light,    SpotLightList      );
LIGHT_LIST_NEW(SunLight,     sun_light,     SunLightList       );

LIGHT_LIST_INSERT(PointLightList, point, PointLight );
LIGHT_LIST_INSERT(SpotLightList,  spot,  SpotLight  );
LIGHT_LIST_INSERT(SunLightList,   sun,   SunLight   );
// clang-format on

LightListSlot light_list_uniform_new_entry(LightListUniform *list,
                                           const LightType type) {

  switch (type) {

  case LightType_Ambient:

    if (list->ambient_count < LIGHT_LIST_ENTRIES_CAPACITY)
      return (LightListSlot){
          .uniform = {.ambient = &list->ambient_light[list->ambient_count]},
          .offset =
              light_list_uniform_offset(list->ambient_count, LightType_Ambient),
          .id = list->ambient_count++,
      };
    break;

  case LightType_Point:
    if (list->point_count < LIGHT_LIST_ENTRIES_CAPACITY)
      return (LightListSlot){
          .uniform = {.point = &list->point_light[list->point_count]},
          .offset =
              light_list_uniform_offset(list->point_count, LightType_Point),
          .id = list->point_count++,
      };
    break;

  case LightType_Spot:
    if (list->spot_count < LIGHT_LIST_ENTRIES_CAPACITY)
      return (LightListSlot){
          .uniform = {.spot = &list->spot_light[list->spot_count]},
          .offset = light_list_uniform_offset(list->spot_count, LightType_Spot),
          .id = list->spot_count++,
      };
    break;

  case LightType_Sun:
    if (list->sun_count < LIGHT_LIST_ENTRIES_CAPACITY)
      return (LightListSlot){
          .uniform = {.sun = &list->sun_light[list->sun_count]},
          .offset = light_list_uniform_offset(list->sun_count, LightType_Sun),
          .id = list->sun_count++,
      };
    break;
  }

  logger_add(LoggerFlag_Error, "Couldn't create new "
                               "light uniform slot. "
                               "Light "
                               "list reached max "
                               "capacity.");

  return (LightListSlot){.uniform = 0, .id = UBO_INDEX_UNFOUND, .offset = 0};
}
