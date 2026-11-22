#ifndef _FREE_LIST_H_
#define _FREE_LIST_H_

#include "utils/defines.h"
#include <stddef.h>
#include <stdint.h>

typedef enum {
  FreeListStatus_Success,
  FreeListStatus_AllocFail,
  FreeListStatus_NotInit,
  FreeListStatus_OutOfBound,
  FreeListStatus_UnfoundEntry,
  FreeListStatus_UndefError
} FreeListStatus;

/* ---------- declaration ----------
   FREE_LIST_TYPE(Type) expands to an anonymous struct type. You add the name
   yourself, so it works for typedefs, struct members and variables:

     typedef FREE_LIST_TYPE(Entity) EntityList;          // named type
     FRLI_VAR(EntityList, entities);                     // zero-initialized
     FRLI_CREATE(&entities, 64, sizeof(Entity), "Entities");
     void process(EntityList *list);                     // by reference

     typedef struct {
       FREE_LIST_TYPE(Entity) entities;                  // struct member
     } World;

   Nothing is initialized by the type itself: zero the parent (calloc / = {0})
   and call FRLI_CREATE.
*/
#define FREE_LIST(Type)                                                        \
  struct {                                                                     \
    Type *entries;                                                             \
    uint8_t *used;                                                             \
    size_t capacity;                                                           \
    size_t count;                                                              \
    size_t type_size;                                                          \
    const char *label;                                                         \
  }

#define FRLI_VAR(Name, var) Name var = {0}

EXTERN_C_BEGIN

//   entries, used, capacity, count, &list.type_size, &list.label,
//   type_size, num, label   (stores type_size and label into the list)
FreeListStatus frli_create(void **, uint8_t **, size_t *, size_t *, size_t *,
                           const char **, size_t, size_t, const char *);

FreeListStatus frli_empty(void *, uint8_t *, size_t, size_t *, size_t);

FreeListStatus frli_free(void **, uint8_t **, size_t *, size_t *);

void *frli_new_entry(void **, uint8_t *, size_t *, size_t *, size_t, size_t *,
                     const char *);

FreeListStatus frli_remove(void *, uint8_t *, size_t, size_t *, size_t, void *,
                           const char *);

FreeListStatus frli_remove_at_index(void *, uint8_t *, size_t, size_t *, size_t,
                                    size_t, const char *);

//  src_entries, src_count, dest_entries, dest_used, dest_capacity, dest_count
FreeListStatus frli_append(const void *, size_t, void **, uint8_t *, size_t *,
                           size_t *, size_t, const char *);

FreeListStatus frli_replace(const void *, size_t, void **, uint8_t *, size_t *,
                            size_t *, size_t, const char *);

FreeListStatus frli_clone(const void *, size_t, void **, uint8_t **, size_t *,
                          size_t *, size_t, const char *);

//  entries, used, capacity, count, type_size, index, src, label
//  Upsert: copies src into slot `index`. If the slot was free, it is marked
//  used and count is incremented.
FreeListStatus frli_set_at_index(void *, uint8_t *, size_t, size_t *, size_t,
                                 size_t, const void *, const char *);

//  Same, but the slot must already be in use (never claims a free slot).
FreeListStatus frli_update_at_index(void *, uint8_t *, size_t, size_t *, size_t,
                                    size_t, const void *, const char *);

//  Returns a pointer to the slot, or NULL if out of bounds or free.
void *frli_get_at_index(void *, const uint8_t *, size_t, size_t, size_t);

EXTERN_C_END

/* ---------- helpers: the only place that knows the argument order ----------
   All macros take a POINTER to the list (use &list for a local variable).
   `l` is evaluated several times: no side effects in the argument.
*/

#define FRLI__TSIZE(l) ((l)->type_size)
#define FRLI__LABEL(l) ((l)->label)

/* pointer forms, for functions that may reallocate (entries, used, cap, count)
 */
#define FRLI__PTRS2(l)                                                         \
  (void **)&(l)->entries, &(l)->used, &(l)->capacity, &(l)->count

/* mixed form used by new_entry/append/replace: void** entries, uint8_t* used,
   size_t* capacity, size_t* count */
#define FRLI__PTRS_MIXED(l)                                                    \
  (void **)&(l)->entries, (l)->used, &(l)->capacity, &(l)->count

/* by-value form used by remove/empty: entries, used, capacity (value), count*
 */
#define FRLI__VALS(l) (l)->entries, (l)->used, (l)->capacity, &(l)->count

/* ---------- wrappers: pass only the list pointer ---------- */

/* frli_create stores label + type_size in the list and allocates. Call first.
   tsize is the real element size you pass, e.g. sizeof(Foo) or sizeof(Foo *).
 */
#define FRLI_CREATE(l, initial_cap, tsize, label_str)                          \
  frli_create(FRLI__PTRS2(l), &(l)->type_size, &(l)->label, (tsize),           \
              (initial_cap), (label_str))

#define FRLI_FREE(l)                                                           \
  frli_free((void **)&(l)->entries, &(l)->used, &(l)->capacity, &(l)->count)

#define FRLI_EMPTY(l) frli_empty(FRLI__VALS(l), FRLI__TSIZE(l))

/* returns typed pointer to the new slot; out_index is a size_t* (or NULL) */
#define FRLI_NEW_ENTRY(l, out_index)                                           \
  ((__typeof__((l)->entries))frli_new_entry(                                   \
      FRLI__PTRS_MIXED(l), FRLI__TSIZE(l), (out_index), FRLI__LABEL(l)))

/* remove by pointer to the element */
#define FRLI_REMOVE(l, item_ptr)                                               \
  frli_remove(FRLI__VALS(l), FRLI__TSIZE(l), (item_ptr), FRLI__LABEL(l))

#define FRLI_REMOVE_AT(l, index)                                               \
  frli_remove_at_index(FRLI__VALS(l), FRLI__TSIZE(l), (index), FRLI__LABEL(l))

/* src_entries, src_count, then dest pieces */
#define FRLI_APPEND(l, src_ptr, n)                                             \
  frli_append((src_ptr), (n), FRLI__PTRS_MIXED(l), FRLI__TSIZE(l),             \
              FRLI__LABEL(l))

#define FRLI_REPLACE(l, src_ptr, n)                                            \
  frli_replace((src_ptr), (n), FRLI__PTRS_MIXED(l), FRLI__TSIZE(l),            \
               FRLI__LABEL(l))

/* clone src -> dst (both pointers; dst gets entries**, used**) */
#define FRLI_CLONE(dst, src)                                                   \
  (((dst)->type_size = (src)->type_size),                                      \
   frli_clone((src)->entries, (src)->count, (void **)&(dst)->entries,          \
              &(dst)->used, &(dst)->capacity, &(dst)->count, FRLI__TSIZE(src), \
              FRLI__LABEL(dst)))

#define FRLI_SET_AT(l, index, src_ptr)                                         \
  frli_set_at_index(FRLI__VALS(l), FRLI__TSIZE(l), (index), (src_ptr),         \
                    FRLI__LABEL(l))

#define FRLI_UPDATE_AT(l, index, src_ptr)                                      \
  frli_update_at_index(FRLI__VALS(l), FRLI__TSIZE(l), (index), (src_ptr),      \
                       FRLI__LABEL(l))

#define FRLI_GET_AT(l, index)                                                  \
  ((__typeof__((l)->entries))frli_get_at_index(                                \
      (l)->entries, (l)->used, (l)->capacity, FRLI__TSIZE(l), (index)))

#endif
