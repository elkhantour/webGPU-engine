#include "./global.h"

#include <cglm/types.h>
#include <cglm/util.h>
#include <cglm/vec3.h>
#include <stddef.h>
#include <stdint.h>

#include "./utils.h"
#include "ao_bake.h"
#include "backend/logger.h"
#include "runtime/geometry/aabb/aabb.h"
#include "runtime/geometry/triangle/triangle.h"
#include "runtime/mesh/mesh.h"
#include "runtime/texture/texture.h"
#include "texture_list.h"

/**
   Bake global ambient occlusion to texture, meaning occlusion based on
   meshes in a scene using a raycasting method.
 */
void ao_bake_global(RendererTextureAO *ao, const AOBakeGlobalDescriptor *desc) {

  Mesh *line = NULL;
  // FIXME if (desc->debug->debug_scene)
  //  scene_debug_ray_create(desc->debug->debug_scene, &line);

  Mesh *mesh = desc->mesh;
  logger_add(LoggerFlag_Process, "Baking Global AO for mesh: %s", mesh->name);

  // COMPARE MESH
  for (size_t c = 0; c < desc->mesh_list->count; c++) {

    Mesh *compare_mesh = desc->mesh_list->entries[c];

    if (mesh == compare_mesh ||
        !aabb_within_distance(&mesh->topology.boundbox.world,
                              &compare_mesh->topology.boundbox.world,
                              desc->settings->max_distance, NULL))

      continue;

    Texture *compare_texture =
        ao_bake_texture_list_find(&ao->texture_list, compare_mesh, NULL);

    // go through the mesh triangles and check if it's occluded
    for (size_t i = 0; i < mesh->topology.base.index.count; i += 3) {

      Triangle source_triangle;
      ao_bake_mesh_triangle(&source_triangle, mesh, i);

      AABB tri_aabb;
      vec3 tri_points[3];
      glm_vec3_copy(source_triangle.a.position, tri_points[0]);
      glm_vec3_copy(source_triangle.b.position, tri_points[1]);
      glm_vec3_copy(source_triangle.c.position, tri_points[2]);

      aabb_from_vec3(&tri_aabb, tri_points, 3);

      if (!aabb_within_distance(&tri_aabb,
                                &compare_mesh->topology.boundbox.world,
                                desc->settings->max_distance, NULL))
        continue;

      uint16_t sampling =
          glm_min(AO_GLOBAL_RAY_MAX_AMOUNT, desc->settings->sample_amount);

      vec3 rays[AO_GLOBAL_RAY_MAX_AMOUNT];
      vec3 ray_normal, ray_scaled_normal;

      triangle_normal(&source_triangle, ray_normal);
      glm_vec3_scale(ray_normal, desc->settings->max_distance,
                     ray_scaled_normal);

      triangle_random_points(&source_triangle, sampling, rays);

      // RAY SAMPLES
      // create a ray on the triangle surface, projects it and check if it
      // collides with another mesh in the scene within a certain distance
      for (int ray = 0; ray < sampling; ray++) {
        vec3 ray_direction;
        glm_vec3_sub(ray_normal, rays[ray], ray_direction);
        glm_normalize(ray_direction);

        vec3 color = {0.0f, 1.0f, 0.0f};

        if (ao_bake_raycast(&(AOBakeRaycastDescriptor){
                .ray_origin = &rays[ray],
                .ray_direction = &ray_direction,
                .source_triangle = &source_triangle,
                .source_texture = desc->texture,
                .compare_texture = compare_texture,
                .compare_mesh = compare_mesh,
                .max_distance = desc->settings->max_distance,
                .texture_size = ao->size,
            }))
          glm_vec3_copy((vec3){1.0f, 0.0f, 0.0f}, color); // red

        if (line && ray < desc->debug->max_ray) {
          vec3 ray_target;
          glm_vec3_add(ray_scaled_normal, rays[ray], ray_target);
          // FIXME scene_debug_ray_add_point(line, rays[ray], ray_target,
          // color);
        }
      }
    }
  }

  // FIXME if (line && desc->debug->debug_scene) {
  //  scene_debug_ray_build(desc->debug->debug_scene, line);
  //}

#ifdef AO_BAKE_HIT_COUNT
  logger_add(LoggerFlag_Debug, "%s hits: %d", mesh->name,
             g_debug_ao_bake_hit_count);
  g_debug_ao_bake_hit_count = 0;
#endif
}
