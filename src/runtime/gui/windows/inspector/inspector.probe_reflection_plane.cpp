#include "inspector.probe_reflection_plane.hpp"
#include "backend/ubo.h"
#include "imgui/imgui.h"
#include "runtime/engine/ubo.h"
#include "runtime/geometry/vertex/attribute.h"
#include "runtime/helper/list.h"
#include "runtime/light/light.h"
#include "runtime/mesh/transform.h"
#include "runtime/probe/reflection/plane.h"
#include "runtime/scene/scene.h"
#include "runtime/selection/selection.h"
#include <cstdio>

void UI::InspectorProbeReflectionPlane::transform_update_callback(
    Scene *scene, EngineUBO *ubo, Renderer *renderer, void *user_data) {

  InspectorProbeReflectionPlane *self =
      (InspectorProbeReflectionPlane *)user_data;

  // FIXME
  // for (size_t i = 0; i < helper->items.count; i++)
  //  ubo_update_queue_insert(scene->ubo, UBOType_Mesh,
  //                          helper->items.entries[i].mesh->ubo_slot.id);

  selection_manager_sync_gizmo(self->selection);
}

void UI::InspectorProbeReflectionPlane::properties_update_callback(
    Scene *scene, EngineUBO *ubo, Renderer *renderer, void *user_data) {

  InspectorProbeReflectionPlane *self =
      (InspectorProbeReflectionPlane *)user_data;
  Helper *helper = self->helper;
  ProbeReflectionPlane *probe = (ProbeReflectionPlane *)helper->origin->target;

  ubo_update_queue_insert(ubo->environment, EnvironmentUBO_ProbeList,
                          scene->probes.ubo_slot.id);
}

void UI::InspectorProbeReflectionPlane::draw() {

  ImGui::BeginChild("##Prop", ImVec2(0, 0), true);
  {

    probe = (ProbeReflectionPlane *)helper->origin->target;

    UI::InputTextCallback<Helper>(helper, gui, "Probe name", sizeof(name_t),
                                  InputFlag_SpanFullWidth, helper_get_name,
                                  helper_set_name, NULL, NULL)
        .draw();

    inspector_tree_list_draw(helper, &transform_attributes, gui);
  }
  ImGui::EndChild();
}
