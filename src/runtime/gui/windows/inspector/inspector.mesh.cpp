#include "inspector.mesh.hpp"
#include "backend/ubo.h"
#include "imgui/imgui.h"
#include "runtime/geometry/vertex/attribute.h"
#include "runtime/gui/components/input.hpp"
#include "runtime/gui/components/spacing.hpp"
#include "runtime/gui/windows/inspector/inspector.hpp"
#include "runtime/gui/windows/vertex_viewer.hpp"
#include "runtime/mesh/transform.h"
#include "runtime/selection/selection.h"

void UI::InspectorMesh::transform_update_callback(Scene *scene,
						  EngineUBO * ubo,
                                                  Renderer *renderer,
                                                  void *user_data) {

  InspectorMesh *self = (InspectorMesh *)user_data;

  // TODO Not sure if we want the mesh uniform to own the pool
  // ubo_update_queue_insert(scene->ubo, UBOType_Mesh,
  //                         self->mesh->ubo_slot.id);

  selection_manager_sync_gizmo(self->selection);
}

void UI::InspectorMesh::draw() {

  ImGui::BeginChild("##Prop", ImVec2(0, 0), true);
  {

    UI::InputTextCallback<Mesh>(mesh, gui, "Mesh name", sizeof(name_t),
                                InputFlag_SpanFullWidth, mesh_get_name,
                                mesh_set_name, NULL, NULL)
        .draw();

    inspector_tree_list_draw(mesh, &transform_attributes, gui);

    UI::Spacing(gui, ThemeSize_Space_Medium).draw_y();
    ImGui::Text("Vertex info");
    ImGui::SameLine();
    if (ImGui::Button("Open table"))
      UI::VertexViewer::open = true;
  }
  ImGui::EndChild();
}
