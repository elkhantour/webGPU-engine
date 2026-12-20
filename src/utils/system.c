#include "system.h"

#include <stdint.h>
#include <stdio.h>

#include "runtime/mesh/mesh.h"

void print_ivec3(const ivec3 vector) {
  printf("%d\t%d\t%d\n", vector[0], vector[1], vector[2]);
}

void print_ivec2(const ivec2 vector) {
  printf("%d\t%d\n", vector[0], vector[1]);
}

void print_ivec4(const ivec4 vector) {
  printf("%d\t%d\t%d\t%d\n", vector[0], vector[1], vector[2], vector[3]);
}

void print_vec3(const vec3 vector) {
  printf("%f\t%f\t%f\n", vector[0], vector[1], vector[2]);
}

void print_vec2(const vec2 vector) { printf("%f\t%f\n", vector[0], vector[1]); }

void print_vec4(const vec4 vector) {
  printf("%f\t%f\t%f\t%f\n", vector[0], vector[1], vector[2], vector[3]);
}

void print_mat4(const mat4 matrix) {
  for (int i = 0; i < 4; i++) {
    print_vec4(matrix[i]);
  }
}

void print_list_float(float *list, size_t count, size_t stride) {

  for (int i = 0; i < count; i++) {

    printf("%f\t", list[i]);

    if ((i + 1) % stride == 0)
      printf("\n");
  }

  if (count % stride != 0)
    printf("\n");
}

void print_list_uint16(uint16_t *list, size_t count, size_t stride) {

  for (int i = 0; i < count; i++) {

    printf("%u\t", list[i]);

    /*if ((i + i) % stride == 0)
      printf("\n");*/
  }
  printf("\n");

  if (count % stride != 0)
    printf("\n");
}

void print_list_uint32(uint32_t *list, size_t count, size_t stride) {

  for (int i = 0; i < count; i++) {

    printf("%u\t", list[i]);

    /*if ((i + i) % stride == 0)
      printf("\n");*/
  }
  printf("\n");

  if (count % stride != 0)
    printf("\n");
}

void print_mesh_tree(Mesh *mesh, uint16_t level) {

  for (uint16_t l = 0; l < level; l++)
    printf("\t");

  if (level != 0)
    printf("L ");

  printf("[%p] %s\n", mesh, mesh->name);

  level++;

  for (int i = 0; i < mesh->children.count; i++)
    print_mesh_tree(mesh->children.entries[i], level);
}

void print_bin(size_t const size, void const *const ptr) {
  unsigned char *b = (unsigned char *)ptr;
  unsigned char byte;
  int i, j;

  for (i = size - 1; i >= 0; i--) {
    for (j = 7; j >= 0; j--) {
      byte = (b[i] >> j) & 1;
      printf("%u", byte);
    }
  }
  puts("");
}

#ifdef DEBUG_MALLOC

#undef malloc
#undef free

void *custom_malloc(size_t size, const char *file, int line) {
  printf("🔴 Allocating %zu bytes at %s:%d\n", size, file, line);
  void *p = malloc(size);
  return p;
}

void custom_free(void *ptr, const char *file, int line) {
  printf("🟢 Freeing memory from %s:%d\n", file, line);
  free(ptr);
}

#endif // DEBUG_MALLOC
