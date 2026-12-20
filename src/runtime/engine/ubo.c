#include "ubo.h"

#include "backend/logger.h"
#include "backend/render_pass/bucket.h"
#include "backend/resource_manager.h"
#include "backend/ubo.h"
#include "engine.h"

UBO_DEFINE_DESCRIPTORS(ViewUBO, VIEW_UBO_LIST);
UBO_DEFINE_DESCRIPTORS(EnvironmentUBO, ENVIRONMENT_UBO_LIST);
UBO_DEFINE_DESCRIPTORS(MeshUBO, MESH_UBO_LIST);

void engine_ubo_init(EngineUBO *ubo) {

  ubo->view = rem_new_ubo();
  ubo_init(ubo->view, &(UBODescriptor){
                          .label = "View",
                          .entries = ViewUBO_DESCRIPTORS,
                          .count = ViewUBO_COUNT,
                      });

  ubo->environment = rem_new_ubo();
  ubo_init(ubo->environment, &(UBODescriptor){
                                 .label = "Environment",
                                 .entries = EnvironmentUBO_DESCRIPTORS,
                                 .count = EnvironmentUBO_COUNT,
                             });
  
  ubo->mesh = rem_new_ubo();
  ubo_init(ubo->mesh, &(UBODescriptor){
                          .label = "Mesh",
                          .entries = MeshUBO_DESCRIPTORS,
                          .count = MeshUBO_COUNT,
                      });
  
  // every bucket reads it (instance group + frustum)
  render_pass_bucket_set_mesh_pool(
      ubo_buffer_handle(ubo->mesh, MeshUBO_Mesh),
      (uint32_t)MeshUBO_DESCRIPTORS[MeshUBO_Mesh].capacity);
}

void engine_ubo_destroy(EngineUBO *ubo) {
  ubo_destroy(ubo->mesh);
  rem_destroy_ubo(ubo->mesh); // TODO move rem in destroy / init ?

  ubo_destroy(ubo->view);
  rem_destroy_ubo(ubo->view);

  ubo_destroy(ubo->environment);
  rem_destroy_ubo(ubo->environment);
}

void engine_ubo_draw_callback(void *data) {
  EngineUBO *ubo = data;
  ubo_draw_callback(ubo->view);
  ubo_draw_callback(ubo->environment);
  ubo_draw_callback(ubo->mesh);
}

/* === shared by every pool === */

static ubo_id_t pool_new(UBO *m, ubo_type_t type, const void *uniform) {
  UBOSlot slot = {.uniform = (void *)uniform};
  if (ubo_insert_entry(m, type, &slot) != UBOStatus_Success) {
    logger_add(LoggerFlag_Warning, "UBO '%s': list %u is full.", m->label,
               type);
    return UBO_INDEX_UNFOUND;
  }
  return slot.id;
}

static UBOStatus pool_update(UBO *m, ubo_type_t type, ubo_id_t id,
                             const void *uniform) {
  const UBOSlot slot = {.id = id, .uniform = (void *)uniform};
  const UBOStatus status = ubo_update_entry(m, type, &slot);
  if (status == UBOStatus_Success)
    ubo_update_queue_insert(m, type, id); // uploaded at the next flush
  return status;
}

static void pool_remove(UBO *m, ubo_type_t type, ubo_id_t id) {
  if (id != UBO_INDEX_UNFOUND)
    ubo_remove_entry(m, type, id);
}

/* === view === */

ubo_id_t engine_new_view(Engine *e, ViewUBOType t, const void *u) {
  return pool_new(e->ubo.view, t, u);
}
UBOStatus engine_update_view(Engine *e, ViewUBOType t, ubo_id_t id,
                             const void *u) {
  return pool_update(e->ubo.view, t, id, u);
}
void engine_remove_view(Engine *e, ViewUBOType t, ubo_id_t id) {
  pool_remove(e->ubo.view, t, id);
}

/* === environment === */

ubo_id_t engine_new_environment(Engine *e, EnvironmentUBOType t,
                                const void *u) {
  return pool_new(e->ubo.environment, t, u);
}
UBOStatus engine_update_environment(Engine *e, EnvironmentUBOType t,
                                    ubo_id_t id, const void *u) {
  return pool_update(e->ubo.environment, t, id, u);
}
void engine_remove_environment(Engine *e, EnvironmentUBOType t, ubo_id_t id) {
  pool_remove(e->ubo.environment, t, id);
}
