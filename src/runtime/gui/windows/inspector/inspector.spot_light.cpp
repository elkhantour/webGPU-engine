#include "inspector.spot_light.hpp"
#include "backend/ubo.h"
#include "imgui/imgui.h"
#include "runtime/engine/ubo.h"
#include "runtime/geometry/vertex/attribute.h"
#include "runtime/helper/list.h"
#include "runtime/light/light.h"
#include "runtime/mesh/transform.h"
#include "runtime/selection/selection.h"

void UI::InspectorSpotLight::transform_update_callback(Scene *scene,
                                                       EngineUBO *ubo,
                                                       Renderer *renderer,
                                                       void *user_data) {

  InspectorSpotLight *self = (InspectorSpotLight *)user_data;

  // FIXME for (size_t i = 0; i < helper->items.count; i++)
  //  ubo_update_queue_insert(scene->ubo, UBOType_Mesh,
  //                          helper->items.entries[i].mesh->ubo_slot.id);

  selection_manager_sync_gizmo(self->selection);
}

void UI::InspectorSpotLight::properties_update_callback(Scene *scene,
                                                        EngineUBO *ubo,
                                                        Renderer *renderer,
                                                        void *user_data) {

  InspectorSpotLight *self = (InspectorSpotLight *)user_data;
  Helper *helper = self->helper;
  SpotLight *light = (SpotLight *)helper->origin->target;

  ubo_update_queue_insert(ubo->environment, EnvironmentUBO_LightList,
                          scene->lights.ubo_slot.id);
}

void UI::InspectorSpotLight::draw() {

  ImGui::BeginChild("##Prop", ImVec2(0, 0), true);
  {

    UI::InputTextCallback<Helper>(helper, gui, "Light name", sizeof(name_t),
                                  InputFlag_SpanFullWidth, helper_get_name,
                                  helper_set_name, NULL, NULL)
        .draw();

    light = (SpotLight *)helper->origin->target;

    {
      // Display either shadow related transform callback or no depending on
      // helper registry type
      if (RegEntryType_Helper_SpotLight == type)
        inspector_tree_list_draw(helper, &transform_attributes, gui);

      else if (RegEntryType_Helper_SpotLightShadow == type)
        inspector_tree_list_draw(helper, &transform_shadow_attributes, gui);
    }

    ImGui::Spacing();
    inspector_tree_list_draw(light, &properties_attributes, gui);
  }
  ImGui::EndChild();
}
