#ifndef _GUI_WINDOW_RENDER_MODE_H_
#define _GUI_WINDOW_RENDER_MODE_H_

#include "backend/renderer/renderer.h"
#include "backend/mesh_config.h"
#include "backend/theme/theme.h"
#include "runtime/gui/windows/types.hpp"
#include "runtime/gui/components/button_group.hpp"
#include "runtime/systems/scene_system.h"
#include <stdint.h>

namespace UI {

class RenderMode : public Window {

  static constexpr RendererDrawMode draw_modes[RendererDrawMode_COUNT] = {
      RendererDrawMode_Boundbox,
      RendererDrawMode_Wireframe,
      RendererDrawMode_Solid,
      RendererDrawMode_Texture,
  };

  static void update_render_mode(Scene *scene, Renderer *renderer, void *mode) {
    scene_system_set_draw_mode(scene, renderer, *(RendererDrawMode *)mode);
  }

public:
  RenderMode(Gui *gui, const char *label) : Window(gui, label) {}
  void draw() override;

  static constexpr uint8_t count = RendererDrawMode_COUNT;
  static constexpr ButtonGroupItem buttons[count] = {
      {
          "mode_boundbox",
          ThemeIcon_RenderMode_Boundbox,
          update_render_mode,
          (void *)&draw_modes[0],
          "Boundbox rendering",
      },
      {
          "mode_wireframe",
          ThemeIcon_RenderMode_Wireframe,
          update_render_mode,
          (void *)&draw_modes[1],
          "Wireframe rendering",
      },
      {
          "mode_solid",
          ThemeIcon_RenderMode_Solid,
          update_render_mode,
          (void *)&draw_modes[2],
          "Solid rendering",
      },
      {
          "mode_texture",
          ThemeIcon_RenderMode_Texture,
          update_render_mode,
          (void *)&draw_modes[3],
          "Texture rendering",
      },
  };
};

} // namespace UI

#endif
