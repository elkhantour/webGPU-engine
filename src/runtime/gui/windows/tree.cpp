#include "tree.hpp"
#include "backend/logger.h"
#include "backend/registry.h"
#include "backend/renderer/renderer.h"
#include "backend/shaders/shaders.h"
#include "backend/theme/theme.h"
#include "imgui/imgui.h"
#include "runtime/gui/components/button_icon.hpp"
#include "runtime/gui/components/tree_item.hpp"
#include "runtime/gui/gui.h"
#include "runtime/light/light.h"
#include "runtime/material/manager.h"
#include "runtime/mesh/mesh.h"
#include "runtime/mesh/material.h"
#include "runtime/probe/reflection/grid.h"
#include "runtime/probe/reflection/plane.h"
#include "runtime/scene/scene.h"
#include "runtime/selection/selection.h"
#include "runtime/systems/mesh_route_system.h"
#include "utils/name.h"

void UI::Tree::draw_mesh(Mesh *mesh, const size_t index) {

  int flag = TreeItemFlag_None;

  if (index % 2 == 0)
    flag |= TreeItemFlag_AltBg;

  if (mesh->children.count)
    flag |= TreeItemFlag_HasChild;

  UI::TreeItemMesh item =
      UI::TreeItemMesh(gui, mesh->name, mesh->id, ThemeIcon_Mesh,
                       theme_size(gui->theme, ThemeSize_Button_InspectorTab),
                       (TreeItemFlag)flag);

  bool draw_label = item.draw();

  if (item.clicked) {
    selection_manager_toggle_mesh(selection, mesh);
    item.close_click();
  }

  item.draw_visibility();
  if (ImGui::IsItemClicked()) {

    RendererStatus mesh_state =
        mesh_route_system_toggle_mesh(scene, renderer, mesh);

    const RenderPipelineType pipeline =
        material_pipeline(mesh_material(mesh, MeshMaterial_Texture));

    const RendererMeshConfig *batch =
        renderer_mesh_config_from_pipeline(pipeline);

    const SelectionType selection_type =
        (batch->flags & RendererMeshFlag_Shadow) ? SelectionType_MeshShadow
                                                 : SelectionType_Mesh;

    // hidden meshes can't be selected
    if (RendererStatus_MeshVisible == mesh_state)
      selection_manager_register_mesh(selection, mesh, mesh->id,
                                      selection_type);
    else if (RendererStatus_MeshHidden == mesh_state)
      selection_manager_unregister_mesh(selection, mesh, selection_type);
  }

  if (draw_label) {
    for (size_t i = 0; i < mesh->children.count; i++)
      draw_mesh(mesh->children.entries[i], i);
    ImGui::TreePop();
  }
}

static const ThemeIcon helper_icon_map[THEME_ICON_COUNT] = {
    [RegEntryType_Helper_AmbientLight] = ThemeIcon_AmbientLight,
    [RegEntryType_Helper_PointLight] = ThemeIcon_PointLight,
    [RegEntryType_Helper_PointLightShadow] = ThemeIcon_PointLight,
    [RegEntryType_Helper_SunLight] = ThemeIcon_SunLight,
    [RegEntryType_Helper_SunLightShadow] = ThemeIcon_SunLight,
    [RegEntryType_Helper_SpotLight] = ThemeIcon_SpotLight,
    [RegEntryType_Helper_SpotLightShadow] = ThemeIcon_SpotLight,
    [RegEntryType_Helper_ProbeReflectionGrid] = ThemeIcon_ProbeReflectionGrid,
    [RegEntryType_Helper_ProbeReflectionPlane] = ThemeIcon_ProbeReflectionPlane,
};

void UI::Tree::draw_helper(Helper *helper, const RegEntryType type,
                           const size_t index) {

  // define icon based on Helper type
  ThemeIcon icon = helper_icon_map[type];

  UI::TreeItemMesh item =
      UI::TreeItemMesh(gui, helper->name, helper->id, icon,
                       theme_size(gui->theme, ThemeSize_Button_InspectorTab),
                       index % 2 == 0 ? TreeItemFlag_AltBg : TreeItemFlag_None);

  if (item.draw()) {
    ImGui::TreePop();
  }

  // select through the origin item (the helper is registered under its id)
  if (item.clicked) {
    selection_manager_toggle_mesh(selection, helper->origin->mesh);
    item.close_click();
  }

  item.draw_visibility();

  // show / hide every item of the helper (same as meshes above)
  if (ImGui::IsItemClicked())
    for (size_t i = 0; i < helper->items.count; i++) {
      Mesh *mesh = helper->items.entries[i].mesh;
      RendererStatus mesh_state =
          mesh_route_system_toggle_mesh(scene, renderer, mesh);

      if (RendererStatus_MeshVisible == mesh_state)
        selection_manager_register_mesh(selection, mesh, helper->id,
                                        SelectionType_Helper);
      else if (RendererStatus_MeshHidden == mesh_state)
        selection_manager_unregister_mesh(selection, mesh,
                                          SelectionType_Helper);
    }
}

void UI::Tree::draw() {

  ImGui::BeginChild("Tree", ImVec2(0, ImGui::GetContentRegionAvail().y * 0.3f),
                    true);
  ImGui::Text("Scene Tree");

  ImGui::BeginChild("Tree items", ImVec2(0, 0), true);
  {
    size_t index = 0;
    for (size_t i = 0; i < gui->tree.count; i++) {

      const RegEntry *entry = reg_lookup(gui->tree.entries[i]);

      switch (entry->type) {

      case RegEntryType_Mesh:
        draw_mesh((Mesh *)entry->ptr, index++);
        break;

      case RegEntryType_Helper_AmbientLight:
      case RegEntryType_Helper_PointLight:
      case RegEntryType_Helper_SunLight:
      case RegEntryType_Helper_SpotLight:
      case RegEntryType_Helper_PointLightShadow:
      case RegEntryType_Helper_SunLightShadow:
      case RegEntryType_Helper_SpotLightShadow:
      case RegEntryType_Helper_ProbeReflectionGrid:
      case RegEntryType_Helper_ProbeReflectionPlane:
        draw_helper((Helper *)entry->ptr, entry->type, index++);
        break;

      default:
        // unhandeld type
        break;
      }
    }
  }
  ImGui::EndChild();
  ImGui::EndChild();
}
