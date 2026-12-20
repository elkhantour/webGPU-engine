#include "scene_system.h"
#include "backend/reflection/draw.h"
#include "backend/render_pass/texture.h"
#include "backend/renderer/renderer.h"
#include "backend/resource_manager.h"
#include "backend/shadow_map/draw.h"
#include "runtime/geometry/line/line.h"
#include "runtime/light/light.h"
#include "runtime/mesh/mesh.h"
#include "backend/pipeline/render.h"
#include "runtime/scene/add.h"
#include "runtime/scene/scene.h"
#include "runtime/helper/grid/grid.h"
#include "runtime/scene/mesh_query.h"
#include "runtime/scene/stat.h"
#include "utils/color.h"

void scene_system_set_draw_mode(Scene *scene, Renderer *renderer,
                                const RendererDrawMode mode) {

  if (mode == renderer->draw_mode)
    return;

  profiler_latency_clear_all(&renderer->profiler);

  // update light / reflections
  if (mode == RendererDrawMode_Texture) {

    const MeshRefList *shadow_meshes;
    scene_mesh_query_with_flags(scene, RendererMeshFlag_Shadow, &shadow_meshes);

    shadow_map_draw_all(&renderer->shadow_map);
  }

  // update renderer drawn render pass configuration
  renderer_set_draw_mode(renderer, mode);
}
