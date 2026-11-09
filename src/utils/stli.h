#ifndef _STATIC_LIST_UTILS_H_
#define _STATIC_LIST_UTILS_H_

#include "utils/defines.h"
#include <stddef.h>
#include <webgpu/webgpu.h>

typedef enum {
  StaticListStatus_Success,
  StaticListStatus_UnfoundEntry,
  StaticListStatus_MaxCapacity,
  StaticListStatus_OutOfRange,
  StaticListStatus_EmptyList,
  StaticListStatus_DuplicateEntry,
} StaticListStatus;

/* ---------- declaration ----------
   STATIC_LIST_TYPE(Type, Capacity) expands to an anonymous struct type. You
   add the name yourself, so it works for typedefs, struct members and
   variables:

     typedef STATIC_LIST_TYPE(int, 64) IdList;           // named type
     STLI_VAR(IdList, ids);                              // zero-initialized
     STLI_CREATE(&ids, sizeof(int), "Ids");
     void process(IdList *list);                         // by reference

     typedef struct {
       STATIC_LIST_TYPE(int, 64) ids;                    // struct member
     } Foo;

   Nothing is initialized by the type itself: zero the parent and call
   STLI_CREATE (sets label, type_size, capacity and count; capacity is
   sizeof(entries) / tsize).
*/
#define STATIC_LIST(Type, Capacity)                                       \
  struct {                                                                     \
    Type entries[Capacity];                                                    \
    size_t count;                                                              \
    size_t capacity;                                                           \
    size_t type_size;                                                          \
    const char *label;                                                         \
  }

#define STLI_VAR(Name, var) Name var = {0}


EXTERN_C_BEGIN

//   &capacity, &count, &list.type_size, &list.label, type_size, num, label
StaticListStatus stli_create(size_t *, size_t *, size_t *, const char **,
                             const size_t, const size_t, const char *);

StaticListStatus stli_insert(void *, size_t, size_t *, size_t, const void *,
                             const char *);
StaticListStatus stli_remove(void *, size_t *, size_t, const void *,
                             const char *);

StaticListStatus stli_shift(void *, size_t *, size_t, const char *);

StaticListStatus stli_empty(void *, size_t *, size_t, const char *);

StaticListStatus stli_remove_at_index(void *, size_t *, size_t, size_t,
                                      const char *);

void *stli_new_entry(void *, size_t, size_t *, size_t, const char *);

void *stli_find(void *, size_t, size_t, const void *, size_t *, const char *);

EXTERN_C_END

/* ---------- helpers: the only place that knows the argument order ----------
   All macros take a POINTER to the list (use &list for a local variable).
   `l` is evaluated several times: no side effects in the argument.
*/

#define STLI__TSIZE(l) ((l)->type_size)
#define STLI__CAP(l) ((l)->capacity) /* set by STLI_CREATE */
#define STLI__LABEL(l) ((l)->label)

/* ---------- wrappers: pass only the list pointer ---------- */

/* stli_create(size_t *capacity, size_t *count, size_t capacity_value, label) */
/* stli_create stores label + type_size and sets capacity/count.
   tsize is the real element size you pass, e.g. sizeof(int). */
#define STLI_CREATE(l, tsize, label_str)                                       \
  stli_create(&(l)->capacity, &(l)->count, &(l)->type_size, &(l)->label,       \
              (tsize), sizeof((l)->entries) / (tsize), (label_str))

/* stli_insert(entries, capacity, count*, type_size, item, label) */
#define STLI_INSERT(l, item_ptr)                                               \
  stli_insert((l)->entries, STLI__CAP(l), &(l)->count, STLI__TSIZE(l),         \
              (item_ptr), STLI__LABEL(l))

/* stli_remove(entries, count*, type_size, item, label) */
#define STLI_REMOVE(l, item_ptr)                                               \
  stli_remove((l)->entries, &(l)->count, STLI__TSIZE(l), (item_ptr),           \
              STLI__LABEL(l))

/* stli_shift(entries, count*, type_size, label) */
#define STLI_SHIFT(l)                                                          \
  stli_shift((l)->entries, &(l)->count, STLI__TSIZE(l), STLI__LABEL(l))

#define STLI_EMPTY(l)                                                          \
  stli_empty((l)->entries, &(l)->count, STLI__TSIZE(l), STLI__LABEL(l))

/* stli_remove_at_index(entries, count*, type_size, index, label) */
#define STLI_REMOVE_AT(l, index)                                               \
  stli_remove_at_index((l)->entries, &(l)->count, STLI__TSIZE(l), (index),     \
                       STLI__LABEL(l))

/* typed pointer to the new slot (NULL on failure) */
#define STLI_NEW_ENTRY(l)                                                      \
  ((__typeof__(&(l)->entries[0]))stli_new_entry(                               \
      (l)->entries, STLI__CAP(l), &(l)->count, STLI__TSIZE(l),                 \
      STLI__LABEL(l)))

/* stli_find(entries, count, type_size, item, size_t *out_index, label)
   returns a typed pointer to the match; out_index is a size_t* (or NULL) */
#define STLI_FIND(l, item_ptr, out_index)                                      \
  ((__typeof__(&(l)->entries[0]))stli_find((l)->entries, (l)->count,           \
                                           STLI__TSIZE(l), (item_ptr),         \
                                           (out_index), STLI__LABEL(l)))

#endif
