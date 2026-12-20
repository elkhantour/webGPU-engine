#include "environment.h"

#include <cglm/vec4.h>

#include "backend/shaders/include/bind_layouts.h"
#include "backend/shaders/include/pbr.h"
#include "backend/std_resources/textures.h"
#include "backend/ubo.h"
#include "runtime/engine/ubo.h"

void scene_environment_init(SceneEnvironment *env, UBO *env_ubo) {

  // init default skybox
  env->skybox.view = std_texture_view(TextureViewType_FloatCube);

  // init fog
  env->fog = (SceneEnvironmentFog){
      .color = {1.0f, 1.0f, 1.0f, 0.0f},
      .density = 600.0f,
      .start_distance = 80.0f,
  };

  env->ubo_slot = ubo_new_entry(env_ubo, EnvironmentUBO_Environment);
  scene_environment_update_uniform(env);
  ubo_upload_entry(env_ubo, EnvironmentUBO_Environment, &env->ubo_slot);
}

void scene_environment_destroy(SceneEnvironment *env) {
  // TODO
}

SceneEnvironmentSkybox *scene_environment_skybox(SceneEnvironment *env) {
  return &env->skybox;
}

void scene_environment_update_uniform(SceneEnvironment *env) {

  SceneEnvironmentUniform *uniform =
      (SceneEnvironmentUniform *)env->ubo_slot.uniform;

  glm_vec4_copy(env->fog.color, uniform->fog.color);
  uniform->fog.density = env->fog.density;
  uniform->fog.start_distance = env->fog.start_distance;
}
