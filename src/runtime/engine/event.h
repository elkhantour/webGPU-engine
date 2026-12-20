#ifndef _ENGINE_EVENT_H_
#define _ENGINE_EVENT_H_

#include "engine.h"

EXTERN_C_BEGIN

/*
  Input-driven view sync. Mouse move, wheel and key down can move the active
  camera, so on each of them:
    1. run the camera controller (orbit, fly...)
    2. queue the camera view upload
    3. refresh the planar reflection views (they mirror the camera) and queue
       their upload + the probe list

  Registered once; the handlers receive the engine and always act on the
  active scene, so they follow scene switches.
*/
void engine_event_register(Engine *);

EXTERN_C_END

#endif
