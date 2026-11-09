#ifndef _DYNAMIC_LIST_H_
#define _DYNAMIC_LIST_H_

#include "utils/defines.h"
#include <stddef.h>
#include <stdio.h>

#define DYLI_INVALID_INDEX SIZE_MAX
#define DYLI_DEFAULT_EXPAND_THRESHOLD 1

typedef enum {
  DynamicListStatus_Success,
  DynamicListStatus_AllocFail,
  DynamicListStatus_UnfoundEntry,
  DynamicListStatus_UndefError,
  DynamicListStatus_OutOfBound,
  DynamicListStatus_InvalidArgument,
  DynamicListStatus_NotInit,
} DynamicListStatus;

/* ---------- declaration ----------
   DYNAMIC_LIST_TYPE(Type) expands to an anonymous struct type. You add the
   name yourself, so it works for typedefs, struct members and variables:

     typedef DYNAMIC_LIST_TYPE(void *) VoidPtrList;      // named type
     DYLI_VAR(VoidPtrList, test);                        // zero-initialized
     DYLI_CREATE(&test, 8, sizeof(void *), "Test");
     void process(VoidPtrList *list);                    // by reference

     typedef struct {
       DYNAMIC_LIST_TYPE(Waiter) waiters;                // struct member
     } Texture;

   Nothing is initialized by the type itself: zero the parent (calloc / = {0})
   and call DYLI_CREATE.
*/
#define DYNAMIC_LIST(Type)                                                     \
  struct {                                                                     \
    Type *entries;                                                             \
    size_t count;                                                              \
    size_t capacity;                                                           \
    size_t type_size;                                                          \
    const char *label;                                                         \
  }

#define DYLI_VAR(Name, var) Name var = {0}

EXTERN_C_BEGIN

//   entries, capacity, count, &list.type_size, &list.label,
//   type_size, num, label   (stores type_size and label into the list)
DynamicListStatus dyli_create(void **, size_t *, size_t *, size_t *,
                              const char **, size_t, size_t, const char *);
DynamicListStatus dyli_expand(void **, size_t *, size_t *, size_t, size_t,
                              const char *);

// appends `amount` items at the end
DynamicListStatus dyli_insert(void **, size_t *, size_t *, size_t, void *,
                              size_t, const char *);

//                    entries, capacity, count, type_size, entry, index,
//                    expand_threshold, label
DynamicListStatus dyli_insert_at(void **, size_t *, size_t *, size_t,
                                 const void *, size_t, float, const char *);

DynamicListStatus dyli_append(const void *, const size_t, void **, size_t *,
                              size_t *, size_t, const char *);

DynamicListStatus dyli_replace(const void *, const size_t, void **, size_t *,
                               size_t *, size_t, const char *);

DynamicListStatus dyli_remove(void *, size_t *, size_t, void *, const char *);

DynamicListStatus dyli_remove_at_index(void *, size_t *, size_t, const size_t,
                                       const char *);

DynamicListStatus dyli_empty(void *, size_t *, size_t);

DynamicListStatus dyli_free(void **, size_t *, size_t *);

void *dyli_new_entry(void **, size_t *, size_t *, size_t, const char *);

DynamicListStatus dyli_clone(const void *, const size_t, void **, size_t *,
                             size_t *, size_t, const char *);

DynamicListStatus dyli_find_index(const void *, size_t, size_t, const void *,
                                  size_t *);

EXTERN_C_END

/* ---------- helpers: the only place that knows the argument order ----------
   All macros take a POINTER to the list (use &list for a local variable).
   `l` is evaluated several times: no side effects in the argument.
*/

/* entries, capacity, count  (matches dyli_*.c parameter order) */
#define DYLI__PTRS(l) (void **)&(l)->entries, &(l)->capacity, &(l)->count
#define DYLI__TSIZE(l) ((l)->type_size)
#define DYLI__LABEL(l) ((l)->label)

/* ---------- wrappers: pass only the list pointer ---------- */

/* dyli_create stores label + type_size in the list and allocates. Call first.
   tsize is the real element size you pass, e.g. sizeof(Foo) or sizeof(Foo *).
 */
#define DYLI_CREATE(l, initial_cap, tsize, label_str)                          \
  dyli_create(DYLI__PTRS(l), &(l)->type_size, &(l)->label, (tsize),            \
              (initial_cap), (label_str))

#define DYLI_EXPAND(l, by)                                                     \
  dyli_expand(DYLI__PTRS(l), DYLI__TSIZE(l), (by), DYLI__LABEL(l))

/* insert: item_ptr points to `amount` contiguous elements, added at the end */
#define DYLI_INSERT(l, item_ptr, amount)                                       \
  dyli_insert(DYLI__PTRS(l), DYLI__TSIZE(l), (item_ptr), (amount),             \
              DYLI__LABEL(l))

/* insert one element at `index`, shifting the rest */
#define DYLI_INSERT_AT(l, item_ptr, index)                                     \
  dyli_insert_at(DYLI__PTRS(l), DYLI__TSIZE(l), (item_ptr), (index),           \
                 DYLI_DEFAULT_EXPAND_THRESHOLD, DYLI__LABEL(l))

/* append: item_ptr + how many items it points to */
#define DYLI_APPEND(l, item_ptr, n)                                            \
  dyli_append((item_ptr), (n), DYLI__PTRS(l), DYLI__TSIZE(l), DYLI__LABEL(l))

#define DYLI_REPLACE(l, item_ptr, n)                                           \
  dyli_replace((item_ptr), (n), DYLI__PTRS(l), DYLI__TSIZE(l), DYLI__LABEL(l))

/* remove: (void *entries, size_t *count, size_t type_size, void *item, label)
   NOTE: dyli_remove compares *(void **)item, so it only works on lists of
   pointers. */
#define DYLI_REMOVE(l, item_ptr)                                               \
  dyli_remove((l)->entries, &(l)->count, DYLI__TSIZE(l), (item_ptr),           \
              DYLI__LABEL(l))

#define DYLI_REMOVE_AT(l, index)                                               \
  dyli_remove_at_index((l)->entries, &(l)->count, DYLI__TSIZE(l), (index),     \
                       DYLI__LABEL(l))

#define DYLI_EMPTY(l) dyli_empty((l)->entries, &(l)->count, DYLI__TSIZE(l))

#define DYLI_FREE(l)                                                           \
  dyli_free((void **)&(l)->entries, &(l)->capacity, &(l)->count)

/* returns a typed pointer to the new zeroed slot (NULL on failure) */
#define DYLI_NEW_ENTRY(l)                                                      \
  ((__typeof__((l)->entries))dyli_new_entry(DYLI__PTRS(l), DYLI__TSIZE(l),     \
                                            DYLI__LABEL(l)))

/* clone src -> dst (both pointers) */
#define DYLI_CLONE(dst, src)                                                   \
  (((dst)->type_size = (src)->type_size),                                      \
   dyli_clone((src)->entries, (src)->count, DYLI__PTRS(dst), DYLI__TSIZE(src), \
              DYLI__LABEL(dst)))

/* find by memcmp; out_index is a size_t* */
#define DYLI_FIND_INDEX(l, target_ptr, out_index)                              \
  dyli_find_index((l)->entries, (l)->count, DYLI__TSIZE(l), (target_ptr),      \
                  (out_index))

#endif
