#ifndef _GUI_WINDOW_INSPECTOR_AMBIENT_LIGHT_H_
#define _GUI_WINDOW_INSPECTOR_AMBIENT_LIGHT_H_

#include "runtime/gui/windows/inspector/inspector.hpp"
#include "runtime/gui/windows/types.hpp"
#include "runtime/helper/light/ambient.h"
#include "runtime/light/light.h"
#include "runtime/light/uniform.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/transform.h"
#include "runtime/scene/scene.h"

namespace UI {

class InspectorAmbientLight : public Window {

public:
  InspectorAmbientLight(Gui *gui, const char *label, Helper *helper)
      : Window(gui, label), helper(helper) {}

  void draw() override;

private:
  Helper *helper;
  AmbientLight *light;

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
                          .accessor_callback =
                              helper_ambient_light_get_position,
                          .mutator_callback = nullptr,
                          .extra_callback = transform_update_callback,
                          .user_data = (void *)this,
                      },
                  },
          },
  };

  InspectorTreeList<AmbientLight> properties_attributes = {
      .label = "Properties",
      .float_list =
          {
              .count = 1,
              .entries =
                  {
                      {
                          .label = "Intensity",
                          .accessor_callback = ambient_light_get_intensity,
                          .mutator_callback = ambient_light_set_intensity,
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
                          .accessor_callback = ambient_light_get_color,
                          .mutator_callback = ambient_light_set_color,
                          .extra_callback = properties_update_callback,
                          .user_data = (void *)this,
                      },
                  },
          },
  };
};

} // namespace UI

#endif
