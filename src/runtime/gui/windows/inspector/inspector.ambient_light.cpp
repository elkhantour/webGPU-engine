#include "inspector.ambient_light.hpp"
#include "backend/ubo.h"
#include "imgui/imgui.h"
#include "runtime/engine/ubo.h"
#include "runtime/geometry/vertex/attribute.h"
#include "runtime/gui/components/input.hpp"
#include "runtime/helper/list.h"
#include "runtime/light/light.h"
#include "runtime/mesh/transform.h"
#include "runtime/scene/scene.h"
#include "runtime/selection/selection.h"

// LEFTOFF GUI match new selection & helper

void UI::InspectorAmbientLight::transform_update_callback(Scene *scene,
                                                          EngineUBO *ubo,
                                                          Renderer *renderer,
                                                          void *user_data) {

  InspectorAmbientLight *self = (InspectorAmbientLight *)user_data;

  // FIXME add mesh update queue if ubo out of mesh uniform

  selection_manager_sync_gizmo(self->selection);
}

void UI::InspectorAmbientLight::properties_update_callback(Scene *scene,
                                                           EngineUBO *ubo,
                                                           Renderer *renderer,
                                                           void *user_data) {

  InspectorAmbientLight *self = (InspectorAmbientLight *)user_data;
  Helper *helper = self->helper;
  AmbientLight *light = (AmbientLight *)helper->origin->target;

  ubo_update_queue_insert(ubo->environment, EnvironmentUBO_LightList,
                          scene->lights.ubo_slot.id);
}

void UI::InspectorAmbientLight::draw() {

  ImGui::BeginChild("##Prop", ImVec2(0, 0), true);
  {

    light = (AmbientLight *)helper->origin->target;

    UI::InputTextCallback<Helper>(helper, gui, "Light name", sizeof(name_t),
                                  InputFlag_SpanFullWidth, helper_get_name,
                                  helper_set_name, NULL, NULL)
        .draw();

    inspector_tree_list_draw(helper, &transform_attributes, gui);

    ImGui::Spacing();
    inspector_tree_list_draw(light, &properties_attributes, gui);
  }
  ImGui::EndChild();
}
