#ifndef _GUI_WINDOW_INSPECTOR_SUN_LIGHT_H_
#define _GUI_WINDOW_INSPECTOR_SUN_LIGHT_H_

#include "backend/registry.h"
#include "runtime/gui/windows/inspector/inspector.hpp"
#include "runtime/gui/windows/types.hpp"
#include "runtime/helper/light/sun.h"
#include "runtime/helper/list.h"
#include "runtime/light/light.h"
#include "runtime/light/uniform.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/transform.h"

namespace UI {

class InspectorSunLight : public Window {

public:
  InspectorSunLight(Gui *gui, const char *label, Helper *helper,
                    const RegEntryType type)
      : Window(gui, label), helper(helper), type(type) {}

  void draw() override;

private:
  const RegEntryType type;
  SunLight *light;
  Helper *helper;

  static void transform_update_callback(Scene *, EngineUBO *, Renderer *,
                                        void *);
  static void properties_update_callback(Scene *, EngineUBO *, Renderer *,
                                         void *);

  InspectorTreeList<Helper> transform_attributes = {
      .label = "Transform",
      .vec3_list =
          {
              .count = 1,
              .entries =
                  {
                      {
                          .label = "Position",
                          .accessor_callback = helper_sun_light_get_position,
                          .mutator_callback = NULL,
                          .extra_callback = transform_update_callback,
                          .user_data = (void *)this,
                      },
                  },
          },
  };

  InspectorTreeList<Helper> transform_shadow_attributes = {
      .label = "Transform",
      .vec3_list =
          {
              .count = 1,
              .entries =
                  {
                      {
                          .label = "Position",
                          .accessor_callback = helper_sun_light_get_position,
                          .mutator_callback = NULL,
                          .extra_callback = transform_update_callback,
                          .user_data = (void *)this,
                      },
                  },
          },
  };

  InspectorTreeList<SunLight> properties_attributes = {
      .label = "Properties",
      .float_list =
          {
              .count = 1,
              .entries =
                  {
                      {
                          .label = "Intensity",
                          .accessor_callback = sun_light_get_intensity,
                          .mutator_callback = sun_light_set_intensity,
                          .extra_callback = properties_update_callback,
                          .user_data = (void *)this,
                      },
                  },
          },
      .color_list =
          {
              .count = 1,
              .entries =
                  {
                      {
                          .label = "Color",
                          .accessor_callback = sun_light_get_color,
                          .mutator_callback = sun_light_set_color,
                          .extra_callback = properties_update_callback,
                          .user_data = (void *)this,
                      },
                  },
          },
  };
};

} // namespace UI

#endif
