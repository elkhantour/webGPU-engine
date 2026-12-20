#ifndef _GUI_COMPONENT_TYPES_H_
#define _GUI_COMPONENT_TYPES_H_

#include "runtime/gui/gui.h"
#include "runtime/scene/scene.h"

namespace UI {

class Component {

public:
  Component(Gui *gui, const char *label)
      : scene(gui->active_scene), renderer(gui->renderer), ubo(gui->ubo),
        gui(gui), label(label) {}
  virtual bool draw() = 0;

protected:
  const char *label;
  Scene *scene;
  Renderer *renderer;
  EngineUBO *ubo;
  Gui *gui;
};

} // namespace UI

#endif
