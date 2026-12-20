#ifndef _GUI_WINDOW_INSPECTOR_SPOT_LIGHT_H_
#define _GUI_WINDOW_INSPECTOR_SPOT_LIGHT_H_

#include "runtime/gui/windows/inspector/inspector.hpp"
#include "runtime/gui/windows/types.hpp"
#include "runtime/helper/light/spot.h"
#include "runtime/light/light.h"
#include "runtime/light/uniform.h"
#include "runtime/mesh/mesh.h"

namespace UI {

class InspectorSpotLight : public Window {

public:
  InspectorSpotLight(Gui *gui, const char *label, Helper *helper,
                     const RegEntryType type)
      : Window(gui, label), helper(helper), type(type) {}

  void draw() override;

private:
  SpotLight *light;
  Helper *helper;
  const RegEntryType type;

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
                          .accessor_callback = helper_spot_light_get_position,
                          .mutator_callback = nullptr,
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
                          .accessor_callback = helper_spot_light_get_position,
                          .mutator_callback = nullptr,
                          .extra_callback = transform_update_callback,
                          .user_data = (void *)this,
                      },
                  },
          },
  };

  InspectorTreeList<SpotLight> properties_attributes = {
      .label = "Properties",
      .float_list =
          {
              .count = 4,
              .entries =
                  {
                      {
                          .label = "Intensity",
                          .accessor_callback = spot_light_get_intensity,
                          .mutator_callback = spot_light_set_intensity,
                          .extra_callback = properties_update_callback,
                          .user_data = (void *)this,
                      },
                      {
                          .label = "Cutoff",
                          .accessor_callback = spot_light_get_cutoff,
                          .mutator_callback = spot_light_set_cutoff,
                          .extra_callback = properties_update_callback,
                          .user_data = (void *)this,
                      },
                      {
                          .label = "Inner Cutoff",
                          .accessor_callback = spot_light_get_inner_cutoff,
                          .mutator_callback = spot_light_set_inner_cutoff,
                          .extra_callback = properties_update_callback,
                          .user_data = (void *)this,
                      },
                      {
                          .label = "Angle",
                          .accessor_callback = spot_light_get_angle,
                          .mutator_callback = spot_light_set_angle,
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
                          .accessor_callback = spot_light_get_color,
                          .mutator_callback = spot_light_set_color,
                          .extra_callback = properties_update_callback,
                          .user_data = (void *)this,
                      },
                  },
          },
  };
};

} // namespace UI

#endif
