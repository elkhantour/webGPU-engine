#include "events.h"

#include <stdint.h>

#include "backend/render_pass/render_pass.h"
#include "backend/renderer/renderer.h"
#include "backend/shadow_map/draw.h"
#include "runtime/camera/raycast/raycast.h"
#include "runtime/engine/ubo.h"
#include "runtime/geometry/line/line.h"
#include "runtime/gizmo/gizmo.h"
#include "runtime/helper/helper.h"
#include "runtime/html_event/add.h"
#include "runtime/input/input.h"
#include "runtime/material/manager.h"
#include "runtime/material/uniform.h"
#include "runtime/mesh/material.h"
#include "runtime/mesh/ref_list.h"
#include "runtime/mesh/uniform.h"
#include "runtime/scene/mesh_query.h"
#include "runtime/systems/mesh_route_system.h"
#include "utils/color.h"

/*
  Mouse / key / draw handlers of the SelectionManager. Every handler receives
  the manager as its data and acts through the selection_manager_* functions;
  nothing here is called from outside the selection module.
*/

typedef struct {
  vec3 *delta;
  const Axis axis;
  const GizmoMode transform_mode;
  SelectionObjectList *selection;
  Scene *scene;
  Renderer *renderer;
  EngineUBO *ubo;
} SelectionTransform;

typedef void (*selection_transform_callback)(SelectionTransform *);

static void selection_event_mesh_transform(SelectionTransform *);
static void selection_event_mesh_shadow_transform(SelectionTransform *);
static void selection_event_helper_transform(SelectionTransform *);

// clang-format off
static const selection_transform_callback transform_callbacks[] = {
    [SelectionType_Mesh] = selection_event_mesh_transform,
    [SelectionType_MeshShadow] = selection_event_mesh_shadow_transform,
    [SelectionType_Helper] = selection_event_helper_transform,
};
// clang-format on

static void selection_event_draw(void *);
static void selection_event_raycast_mesh(CameraRaycastCallback *,
                                         const EmscriptenMouseEvent *, void *);
static void selection_event_raycast_gizmo_down(CameraRaycastCallback *,
                                               const EmscriptenMouseEvent *,
                                               void *);
static void selection_event_raycast_gizmo_hover(CameraRaycastCallback *,
                                                const EmscriptenMouseEvent *,
                                                void *);
static bool selection_event_mouse_up(int, const EmscriptenMouseEvent *, void *);
static void selection_event_key_select_all(KeyRecordSequence *, void *);
static void selection_event_key_set_gizmo_mode(KeyRecordSequence *, void *);
static void selection_event_key_transform(KeyRecordSequence *, void *);

static void selection_events_register_mouse(SelectionManager *);
static void selection_events_register_keys(SelectionManager *);

/* === Register === */

void selection_events_register(SelectionManager *selection) {

  selection_events_register_mouse(selection);
  selection_events_register_keys(selection);

  renderer_add_draw_callback(selection->renderer, selection_event_draw,
                             (void *)selection, RendererDrawMode_All);
}

void selection_events_unregister(SelectionManager *selection) {
  // TODO: remove what selection_events_register added: the mesh + gizmo
  // raycasts, the mouse up event and key sequences (owner: scene id), and the
  // draw callback (data: this manager).
  (void)selection;
}

/**
   To transform the selected meshes and gizmo we poll the mouse event and check
   if the selection has count.

   The raycast / html events are only used to:
     1. push/pop mesh from the selection (on right click)
     2. update the gizmo transform active axis (on left click)

   Then every frame, while the gizmo is active, the selection is transformed
   with the gizmo delta.
 */
void selection_event_draw(void *data) {

  SelectionManager *selection = (SelectionManager *)data;
  Scene *scene = selection->scene;
  Gizmo *gizmo = selection->gizmo;

  if (gizmo->cache.init_distance == 0.0f)
    return;

  // 1. transform gizmo (once: the delta is the same for every filter)
  vec3 delta;
  gizmo->transform_callback[gizmo->mode](gizmo, scene->active_camera,
                                         &scene->viewport, &delta);

  // 2. each filter transforms its selection with the gizmo delta
  for (int i = 0; i < SELECTION_TYPE_COUNT; i++) {
    transform_callbacks[i](&(SelectionTransform){
        .selection = &selection->filters[i].selection,
        .delta = &delta,
        .axis = gizmo->axis,
        .transform_mode = gizmo->mode,
        .scene = selection->scene,
        .renderer = selection->renderer,
        .ubo = selection->ubo,
    });
  }
}

/**

   ▗▄▄▄▖▗▄▄▖  ▗▄▖ ▗▖  ▗▖ ▗▄▄▖▗▄▄▄▖ ▗▄▖ ▗▄▄▖ ▗▖  ▗▖
     █  ▐▌ ▐▌▐▌ ▐▌▐▛▚▖▐▌▐▌   ▐▌   ▐▌ ▐▌▐▌ ▐▌▐▛▚▞▜▌
     █  ▐▛▀▚▖▐▛▀▜▌▐▌ ▝▜▌ ▝▀▚▖▐▛▀▀▘▐▌ ▐▌▐▛▀▚▖▐▌  ▐▌
     █  ▐▌ ▐▌▐▌ ▐▌▐▌  ▐▌▗▄▄▞▘▐▌   ▝▚▄▞▘▐▌ ▐▌▐▌  ▐▌

 */

static const mesh_transform_callback transform_callback_mesh[] = {
    [GizmoMode_Position] = mesh_set_position,
    [GizmoMode_Rotation] = mesh_set_rotation,
    [GizmoMode_Scale] = mesh_set_scale,
};

/**
   Update the mesh probes uniform (planar and grid) if the mesh goes within or
   out of the probe bounds/radius
 */
void selection_event_mesh_update_probe_uniform(
    Mesh *mesh, ProbeReflectionGridList *grid_list,
    ProbeReflectionPlaneList *plane_list, UBO *ubo) {
  size_t i = 0;

  for (i = 0; i < plane_list->count; i++) {

    ProbeReflectionPlane *probe = &plane_list->entries[i];
    bool intersect =
        aabb_intersect(&mesh->topology.boundbox.world, &probe->boundbox);

    if (intersect)
      mesh_set_probe_reflection_plane(mesh, ubo, MeshUBO_Mesh, i);
    else
      mesh_clear_probe_reflection_plane(mesh, ubo, MeshUBO_Mesh);
  }

  for (i = 0; i < grid_list->count; i++) {

    ProbeReflectionGrid *grid = grid_list->entries[i];
    bool intersect =
        aabb_intersect(&mesh->topology.boundbox.world, &grid->boundbox);

    // if (intersect)
  }
}

static void selection_event_mesh_transform_core(Mesh *mesh,
                                                vec3 *init_attribute,
                                                SelectionTransform *desc) {

  // calculate offset from delta
  vec3 offset_attribute;
  glm_vec3_add(*init_attribute, *desc->delta, offset_attribute);

  // transform mesh
  transform_callback_mesh[desc->transform_mode](mesh, offset_attribute);
}

/* Mesh based transform */
static void selection_event_mesh_transform(SelectionTransform *desc) {

  for (size_t i = 0; i < desc->selection->count; i++) {
    Mesh *mesh = desc->selection->entries[i].mesh;
    vec3 *init_attribute = &desc->selection->entries[i].initial_attribute;

    // transform mesh
    selection_event_mesh_transform_core(mesh, init_attribute, desc);
  }
}

/* Mesh shadow based transform.
   Note that this filter only incudes meshes that are in the LitShadow
   pipelines
 */

static void selection_event_mesh_shadow_transform(SelectionTransform *desc) {

  Scene *scene = desc->scene;
  Renderer *renderer = desc->renderer;

  for (size_t i = 0; i < desc->selection->count; i++) {
    Mesh *mesh = desc->selection->entries[i].mesh;
    vec3 *init_attribute = &desc->selection->entries[i].initial_attribute;
    // transform mesh
    selection_event_mesh_transform_core(mesh, init_attribute, desc);
  }

  // recalculate shadow maps
  if (renderer->draw_mode == RendererDrawMode_Texture) {

    const MeshRefList *shadow_meshes;
    scene_mesh_query_with_flags(scene, RendererMeshFlag_Shadow, &shadow_meshes);

    shadow_map_draw_all(&renderer->shadow_map);
  }
}

static void selection_event_helper_transform_core(
    HelperItem *item, vec3 *init_attribute,
    helper_transform_callback transform_callback, SelectionTransform *desc) {

  Scene *scene = desc->scene;
  Renderer *renderer = desc->renderer;

  //  calculate offset from delta
  vec3 offset_attribute;
  glm_vec3_add(*init_attribute, *desc->delta, offset_attribute);

  // transform helper via their own callback
  if (transform_callback == NULL)
    return;

  transform_callback(&(HelperItemTransform){
      .item = item,
      .value = offset_attribute,
      .renderer = renderer,
      .light_list = &scene->lights,
      .probe_list = &scene->probes,
      .ubo = desc->ubo,
  });
}

/*
  HelperItem based transform

   .--------------------------------------------------------------.
   |                       Actives Meshes                         |
   |------------------------------.-------------------------------|
   | Mesh 1 |  Mesh 2  |  Mesh 3  |  Mesh 1  |  Mesh 2  | Mesh 3  |
   |------------------------------+-------------------------------|
   |           HelperItem 1              |            HelperItem 2 |
   '------------------------------'-------------------------------'

 */
static void selection_event_helper_transform(SelectionTransform *desc) {

  for (size_t i = 0; i < desc->selection->count; i++) {

    vec3 *init_attribute = &desc->selection->entries[i].initial_attribute;

    const RegEntry *reg_entry = reg_lookup(desc->selection->entries[i].target);
    if (reg_entry == NULL)
      continue;

    Helper *helper = (Helper *)reg_entry->ptr;
    for (size_t j = 0; j < helper->items.count; j++) {
      HelperItem *item = &helper->items.entries[j];
      selection_event_helper_transform_core(
          item, init_attribute, item->transform_callback[desc->transform_mode],
          desc);
    }
  }
}

/**
   ▗▖  ▗▖ ▗▄▖ ▗▖ ▗▖ ▗▄▄▖▗▄▄▄▖
   ▐▛▚▞▜▌▐▌ ▐▌▐▌ ▐▌▐▌   ▐▌
   ▐▌  ▐▌▐▌ ▐▌▐▌ ▐▌ ▝▀▚▖▐▛▀▀▘
   ▐▌  ▐▌▝▚▄▞▘▝▚▄▞▘▗▄▄▞▘▐▙▄▄▖

   1. right click raycast: push/pop meshes from the selection
   2. left click raycast: on the gizmo only, to pick the active axis
   3. hover raycast: gizmo handle highlight
   4. mouse up: release the gizmo
 */

void selection_events_register_mouse(SelectionManager *selection) {

  Scene *scene = selection->scene;

  // right click raycast on scene main camera (to select meshes)
  camera_raycast(
      scene->camera,
      &(CameraRaycastDescriptor){
          .label = "Selection - Mesh Raycast Callback",
          .target = CameraRaycastTarget_MousePosition,
          .event = CameraRaycastEvent_MouseDown,
          .space = CameraRaycastSpace_WorldSpace,
          .bound = CameraRaycastBound_OBB,
          .viewport = &scene->viewport,
          .callback = selection_event_raycast_mesh,
          .data = (void *)selection,
          .size = 0,
          .include =
              &(MeshRefListArray){
                  .entries =
                      {
                          &selection->filters[SelectionType_Mesh].meshes,
                          &selection->filters[SelectionType_MeshShadow].meshes,
                          &selection->filters[SelectionType_Helper].meshes,
                      },
                  .count = SELECTION_TYPE_COUNT,
                  .capacity = SELECTION_TYPE_COUNT,
              },
          .exclude = 0,
      },
      CameraRaycastAlloc_All);

  // gizmo raycast: only the handles of the active mode (list built in init)
  static const struct {
    CameraRaycastEvent event;
    camera_raycast_callback callback;
  } gizmo_events[2] = {
      {
          .event = CameraRaycastEvent_MouseDown,
          .callback = selection_event_raycast_gizmo_down,
      },
      {
          .event = CameraRaycastEvent_MouseHover,
          .callback = selection_event_raycast_gizmo_hover,
      },
  };

  for (uint8_t i = 0; i < 2; i++)
    camera_raycast(scene->camera,
                   &(CameraRaycastDescriptor){
                       .label = "Selection - Gizmo Raycast Callback",
                       .target = CameraRaycastTarget_MousePosition,
                       .event = gizmo_events[i].event,
                       // use screen-space since gizmo have fixed scale
                       .space = CameraRaycastSpace_ScreenSpace,
                       .screen_space_size = GIZMO_SIZE,
                       .include = &selection->gizmo_raycast,
                       .exclude = 0,
                       .viewport = &scene->viewport,
                       .callback = gizmo_events[i].callback,
                       .data = (void *)selection,
                       .size = 0,
                   },
                   CameraRaycastAlloc_None);

  // release the gizmo on mouse up
  html_event_add_mouse_up(&(HTMLEventMouse){
      .owner = scene->id,
      .callback = selection_event_mouse_up,
      .destructor = NULL,
      .data = (void *)selection,
      .size = 0,
  });
}

void selection_event_raycast_mesh(CameraRaycastCallback *cast_data,
                                  const EmscriptenMouseEvent *mouseEvent,
                                  void *data) {

  SelectionManager *selection = (SelectionManager *)data;

  if (mouseEvent->button != 2)
    return;

  // first hit only (closest to camera), nothing hit: deselect everything
  if (cast_data->hits->count > 0) {
    selection_manager_toggle_mesh(selection, cast_data->hits->entries[0].mesh);
  } else {
    selection_manager_empty(selection);
    selection_manager_sync_gizmo(selection);
    selection_manager_refresh_highlight(selection);
  }
}

/**
   Left click raycast callback.
   Check if one of the gizmo handles is clicked and define the axis.
 */
void selection_event_raycast_gizmo_down(CameraRaycastCallback *cast_data,
                                        const EmscriptenMouseEvent *mouseEvent,
                                        void *data) {

  SelectionManager *selection = (SelectionManager *)data;

  if (mouseEvent->button != 0 || cast_data->hits->count == 0)
    return;

  Mesh *hit = cast_data->hits->entries[0].mesh;
  if (hit == NULL)
    return;

  Scene *scene = selection->scene;
  Gizmo *gizmo = selection->gizmo;

  // if init distance > 0, the gizmo is already active (from the hotkey for
  // instance)
  if (gizmo->cache.init_distance == 0.0) {

    // map active axis from hit handle pointer
    gizmo_set_axis_from_mesh(gizmo, hit);

    // cache selection initial attributes
    selection_manager_cache_initial_attributes(selection, gizmo->mode);

    // set active handle from current mode and initialize offset
    gizmo_set_active(gizmo, scene->active_camera, &scene->viewport);
  }
}

/**
   Hover on gizmo raycast callback: highlight the hovered handle.
 */
void selection_event_raycast_gizmo_hover(CameraRaycastCallback *cast_data,
                                         const EmscriptenMouseEvent *mouseEvent,
                                         void *data) {

  SelectionManager *selection = (SelectionManager *)data;
  Gizmo *gizmo = selection->gizmo;
  CameraRaycastHit *hit = NULL;

  // Since we receive multiple hits (gizmo-mode agnostic) we need to filter
  // down and select the hit from the right gizmo_mode, else we may hover the
  // rotate gizmo being in the position mode.
  for (size_t i = 0; i < cast_data->hits->count; i++) {

    if (mesh_ref_list_find(&gizmo->interactive_handles[gizmo->mode],
                           cast_data->hits->entries[i].mesh, NULL)) {
      hit = &cast_data->hits->entries[i];
      break;
    }
  }

  if (hit == NULL) {
    if (cast_data->last_hit->mesh != NULL &&
        g_input.mouse.state[InputMouseButton_Left] == InputMouseState_Up)
      gizmo_reset_color_uniform(gizmo, selection->materials);
    return;
  }

  // update only once
  if (cast_data->last_hit->mesh != hit->mesh &&
      // if mouse is down >> lock
      g_input.mouse.state[InputMouseButton_Left] == InputMouseState_Up) {

    gizmo_reset_color_uniform(gizmo, selection->materials);

    // update hovered gizmo color
    const Material *mat = mesh_material(hit->mesh, MeshMaterial_Texture);
    WireframeMaterialUniform uniform = {.thickness = LINE_THICKNESS_BASE};
    glm_vec4_copy((float *)COLOR_GIZMO_HOVER, uniform.color);
    material_set_params(selection->materials, mat, (void *)&uniform);
  }
}

/**
   Release the gizmo: the draw callback stops transforming the selection until
   it is grabbed again.
 */
bool selection_event_mouse_up(int eventType,
                              const EmscriptenMouseEvent *mouseEvent,
                              void *data) {

  SelectionManager *selection = (SelectionManager *)data;

  gizmo_clear_active(selection->gizmo);
  selection_manager_clear_initial_attributes(selection);

  return EM_FALSE;
}

/**
    ▗▖ ▗▖▗▄▄▄▖▗▖  ▗▖▗▄▄▖  ▗▄▖  ▗▄▖ ▗▄▄▖ ▗▄▄▄
    ▐▌▗▞▘▐▌    ▝▚▞▘ ▐▌ ▐▌▐▌ ▐▌▐▌ ▐▌▐▌ ▐▌▐▌  █
    ▐▛▚▖ ▐▛▀▀▘  ▐▌  ▐▛▀▚▖▐▌ ▐▌▐▛▀▜▌▐▛▀▚▖▐▌  █
    ▐▌ ▐▌▐▙▄▄▖  ▐▌  ▐▙▄▞▘▝▚▄▞▘▐▌ ▐▌▐▌ ▐▌▐▙▄▄▀
 */

typedef struct {
  keyrec_t sequence[3];
  size_t count;
  input_keyrec_callback callback;
  Axis axis;
  GizmoMode mode;
} SelectionKeySequence;

static const uint8_t seq_count_select = 1;
static const uint8_t seq_count_mode = 3;
static const uint8_t seq_count_transform = 6;
static SelectionKeySequence selection_key_sequences_select[1] = {
    // select all
    {
        .sequence = {'A'},
        .count = 1,
        .callback = selection_event_key_select_all,
    },
};

static SelectionKeySequence selection_key_sequences_mode[3] = {
    // mode switch
    {
        .sequence = {'G'},
        .count = 1,
        .callback = selection_event_key_set_gizmo_mode,
        .mode = GizmoMode_Position,
    },
    {
        .sequence = {'S'},
        .count = 1,
        .callback = selection_event_key_set_gizmo_mode,
        .mode = GizmoMode_Scale,
    },
    {
        .sequence = {'R'},
        .count = 1,
        .callback = selection_event_key_set_gizmo_mode,
        .mode = GizmoMode_Rotation,
    },
};

static SelectionKeySequence selection_key_sequences_transform[6] = {
    // transform view/general
    {
        .sequence = {'G'},
        .count = 1,
        .callback = selection_event_key_transform,
        .axis = Axis_View,
        .mode = GizmoMode_Position,
    },
    {
        .sequence = {'R'},
        .count = 1,
        .callback = selection_event_key_transform,
        .axis = Axis_View,
        .mode = GizmoMode_Rotation,
    },
    {
        .sequence = {'S'},
        .count = 1,
        .callback = selection_event_key_transform,
        .axis = Axis_XYZ,
        .mode = GizmoMode_Scale,
    },
    // transform axis
    {
        .sequence = {'X'},
        .count = 1,
        .callback = selection_event_key_transform,
        .axis = Axis_X,
    },
    {
        .sequence = {'Y'},
        .count = 1,
        .callback = selection_event_key_transform,
        .axis = Axis_Y,
    },
    {
        .sequence = {'Z'},
        .count = 1,
        .callback = selection_event_key_transform,
        .axis = Axis_Z,
    },
};

static const uint8_t seq_count = 3;
/**
   List of hot key sequences.
   Note that the order is important. Switching entry 2 and 3 will break the
   overall sequence logic (1 hit G -> switch mode, 2 hit G -> transform).
 */
static const struct {
  SelectionKeySequence *sequences;
  size_t count;
} selection_key_sequences[3] = {
    {
        .sequences = selection_key_sequences_select,
        .count = seq_count_select,
    },
    {
        .sequences = selection_key_sequences_transform,
        .count = seq_count_transform,
    },
    {
        .sequences = selection_key_sequences_mode,
        .count = seq_count_mode,
    },
};

void selection_events_register_keys(SelectionManager *selection) {

  Scene *scene = selection->scene;

  for (size_t i = 0; i < seq_count; i++) {

    // dispatch to global input key record sequence
    SelectionKeySequence *sequences = selection_key_sequences[i].sequences;
    size_t count = selection_key_sequences[i].count;

    for (size_t j = 0; j < count; j++) {
      SelectionKeySequence *seq = &sequences[j];
      input_key_sequence_add(&(KeyRecordSequence){
          .sequence = seq->sequence,
          .callback = seq->callback,
          .count = seq->count,
          .data = (void *)selection,
          .owner = scene->id,
      });
    }
  }
}

void selection_event_key_select_all(KeyRecordSequence *seq, void *data) {

  if (g_input.locked & InputLockState_Keyboard)
    return;

  selection_manager_toggle_all((SelectionManager *)data);
}

void selection_event_key_set_gizmo_mode(KeyRecordSequence *seq, void *data) {

  if (g_input.locked & InputLockState_Keyboard)
    return;

  // search for same sequence in static array and assign mode to gizmo
  for (size_t i = 0; i < seq_count_mode; i++)
    if (keyrec_sequence_equal(selection_key_sequences_mode[i].sequence,
                              seq->sequence, seq->count)) {
      selection_manager_set_gizmo_mode((SelectionManager *)data,
                                       selection_key_sequences_mode[i].mode);
      return;
    }
}

void selection_event_key_transform(KeyRecordSequence *current_seq, void *data) {

  if (g_input.locked & InputLockState_Keyboard)
    return;

  SelectionManager *selection = (SelectionManager *)data;
  Scene *scene = selection->scene;
  Gizmo *gizmo = selection->gizmo;

  // use the count as a flag to detect if gizmo already active or not
  if (selection_manager_count(selection) == 0)
    return;

  // reset selection initial cached attributes
  selection_manager_clear_initial_attributes(selection);

  for (size_t i = 0; i < seq_count_transform; i++) {

    SelectionKeySequence *key_seq = &selection_key_sequences_transform[i];
    // find equal key sequence
    if (keyrec_sequence_equal(current_seq->sequence, key_seq->sequence,
                              current_seq->count)) {

      // If gizmo is NOT already in the mode we do NOT transform
      // only switch mode
      if (key_seq->mode != gizmo->mode)
        return;

      // map axis from static sequences
      gizmo->axis = key_seq->axis;

      // cache selection initial attributes
      selection_manager_cache_initial_attributes(selection, gizmo->mode);

      // set active handle from current mode and initialize offset
      gizmo_set_active(gizmo, scene->active_camera, &scene->viewport);
    }
  }
}
