#ifndef _GUI_WINDOW_INSPECTOR_RENDER_H_
#define _GUI_WINDOW_INSPECTOR_RENDER_H_

#include "backend/context.h"
#include "backend/renderer/renderer.h"
#include "runtime/gui/windows/inspector/tab.hpp"

namespace UI {

class RenderTab : public InspectorTab {

public:
  RenderTab(Gui* gui, const ThemeIcon icon, const char *label)
      : InspectorTab(gui, icon, label) {}
  void draw() override;

private:
  int width = context_width();
  int height = context_height();
  float fov = viewport_fov(&scene->viewport);
  float near_clip = viewport_near_clip(&scene->viewport);
  float far_clip = viewport_far_clip(&scene->viewport);
  float dpi = (float)renderer_dpi(renderer);
  RenderPipelineMultisampleCount multisample = renderer_multisample(renderer);

  static constexpr RenderPipelineMultisampleCount multisample_count[2] = {
      PipelineMultisampleCount_1x,
      PipelineMultisampleCount_4x,
  };
};

} // namespace UI

#endif
