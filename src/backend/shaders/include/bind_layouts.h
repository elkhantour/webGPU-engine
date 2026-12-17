/* ---------------------------------------------------------------------------
 * Bind group layouts shared by shaders AND the C engine.
 *
 * Pure #defines: valid C and valid Slang (Slang runs the C preprocessor).
 * Include it from the engine when creating WGPUBindGroupLayout /
 * WGPUBindGroupEntry, and from the Slang binding modules.
 *
 * Rule: a bind group used by 2+ shaders is described HERE. Bind groups that
 * belong to a single shader stay as literals in that shader's file.
 * ------------------------------------------------------------------------- */
#ifndef BIND_LAYOUTS_H
#define BIND_LAYOUTS_H

/* ---- render pass groups ---------------------------------------------------
 * Ordered by how often they change (least first). Every mesh pipeline uses
 * the same order, so each owner binds exactly one group:
 *
 *   0  scene        view uniforms            render pass  (once per pass)
 *   1  instance     meshes, visible, instances  bucket    (once per bucket)
 *   2  material     declared in the shader   batch        (per batch)
 *   3  environment  lights / probes / shadows (lit pipelines only)
 *
 * A pipeline without a material just stops at group 1: no empty group to
 * bind. Group 0 is the same layout everywhere (mvp_layout: one View with a
 * dynamic offset), whether the view is a camera, a light or a probe face.
 *
 * Instance lookup (bindings/instance.slang):
 *   slot = visible[instance_index]
 *   mesh = meshes[instances[slot].mesh]   (engine mesh pool, shared) 
 * instance_index = firstInstance + i, so every draw sets
 *   firstInstance = start of its batch in `visible`
 * (indirect draws need the IndirectFirstInstance device feature). */
enum {
  SCENE_GROUP = 0,
  SCENE_VIEW_BINDING = 0, /* uniform  View (dynamic): camera, light, probe */

  INSTANCE_GROUP = 1,
  INSTANCE_MESHES_BINDING = 0,    /* storage, read  array<MeshData>    */
  INSTANCE_VISIBLE_BINDING = 1,   /* storage, read  array<u32>         */
  INSTANCE_INSTANCES_BINDING = 2, /* storage, read  array<InstanceRef> */

  MATERIAL_GROUP = 2,

  /* shared by every lit pipeline (pbr, reflection, glass): same layout, so
   * the pass can bind it once for all of them */
  ENVIRONMENT_GROUP = 3,
  ENVIRONMENT_UNIFORM_BINDING = 0,        /* uniform  Environment          */
  ENVIRONMENT_LIGHTS_BINDING = 1,         /* uniform  LightList            */
  ENVIRONMENT_PROBES_BINDING = 2,         /* uniform  ProbeList            */
  ENVIRONMENT_POINT_SHADOW_BINDING = 3,   /* texture  cube array (depth)   */
  ENVIRONMENT_DIR_SHADOW_BINDING = 4,     /* texture  2d array (depth)     */
  ENVIRONMENT_SHADOW_SAMPLER_BINDING = 5, /* sampler  comparison           */
  ENVIRONMENT_PLANE_TEXTURE_BINDING = 6,  /* texture  2d array             */
  ENVIRONMENT_GRID_TEXTURE_BINDING = 7,   /* texture  cube array           */
  ENVIRONMENT_SKYBOX_BINDING = 8,         /* texture  cube                 */
  ENVIRONMENT_SAMPLER_BINDING = 9,        /* sampler  filtering            */

  /* ---- image filter: every compute pass that maps one texture to another ---
   *   src texture + sampler -> dst storage texture (rgba8unorm, write)
   *   binding 3 is an OPTIONAL per-filter uniform (colormap, kawase, ...) */

  IMAGE_FILTER_GROUP = 0,
  IMAGE_FILTER_SRC_BINDING = 0,     /* texture_2d<f32>            */
  IMAGE_FILTER_SAMPLER_BINDING = 1, /* sampler                    */
  IMAGE_FILTER_DST_BINDING = 2,     /* texture_storage_2d, write  */
  IMAGE_FILTER_PARAMS_BINDING = 3,  /* uniform (optional)         */

  /* workgroup is TILE x TILE; dispatch ceil(width/TILE) x ceil(height/TILE) */
  IMAGE_FILTER_TILE_SIZE = 8,
};

#endif /* BIND_LAYOUTS_H */
