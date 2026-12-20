#ifndef _GUI_WINDOW_TYPES_H_
#define _GUI_WINDOW_TYPES_H_

#include "runtime/gui/gui.h"
#include "runtime/scene/scene.h"

namespace UI {

class Window {

public:
  Window(Gui *gui, const char *label)
      : scene(gui->active_scene), renderer(gui->renderer),
        selection(gui->selection), helpers(gui->helpers), gui(gui),
        label(label) {}
  virtual void draw() = 0;

protected:
  const char *label;
  Scene *scene;
  Renderer *renderer;
  SelectionManager *selection;
  HelperManager *helpers;
  Gui *gui;
};

} // namespace UI

#endif
