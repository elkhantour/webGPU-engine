#include "remove.h"

#include <string.h>
#include <stdlib.h>

#include "html_event.h"
#include "backend/registry.h"

static void html_event_remove(void *, size_t *, size_t, size_t);
static void html_event_traverse_remove(void *, size_t *, size_t, size_t);

void html_event_remove(void *entries, size_t *count, size_t index,
                       size_t type_size) {

  if (index >= *count)
    return;

  char *bytes = (char *)entries;
  HTMLEventVoid *event = (HTMLEventVoid *)(bytes + index * type_size);

  // free data
  if (event->data != NULL) {
    free(event->data);
    event->data = NULL;
    event->size = 0;
  }

  // shift array bytes
  if (index < *count - 1) {
    memmove(&bytes[index * type_size], &bytes[(index + 1) * type_size],
            (*count - index - 1) * type_size);
  }

  (*count)--;
}

/**
   Go through the event list and check each event owner if it matches the given
   id
 */
void html_event_traverse_remove(void *entries, size_t *count, size_t id,
                                size_t type_size) {

  // C doesn't allow pointer arithmetic on void* array, so converts to bytes to
  // manipulate it
  char *bytes = (char *)entries;

  for (size_t i = 0; i < *count;) {
    HTMLEventVoid *event = (HTMLEventVoid *)(bytes + i * type_size);
    if (event->owner == id)
      // do not increment i automaticall cause we shift item to left
      // (so no point incrementing, next element becomes "in place")
      html_event_remove(entries, count, i, type_size);
    else
      // only increment when not removed
      i++;
  }
}

// mouse events
void html_event_remove_mouse_down(reg_id_t id) {

  void *entries = g_html_event.mouse_down.entries;
  size_t *count = &g_html_event.mouse_down.count;
  size_t type_size = sizeof(HTMLEventMouse);

  html_event_traverse_remove(entries, count, id, type_size);
}

void html_event_remove_mouse_up(reg_id_t id) {

  void *entries = g_html_event.mouse_down.entries;
  size_t *count = &g_html_event.mouse_down.count;
  size_t type_size = sizeof(HTMLEventMouse);

  html_event_traverse_remove(entries, count, id, type_size);
}

void html_event_remove_mouse_move(reg_id_t id) {

  void *entries = g_html_event.mouse_move.entries;
  size_t *count = &g_html_event.mouse_move.count;
  size_t type_size = sizeof(HTMLEventMouse);

  html_event_traverse_remove(entries, count, id, type_size);
}

// wheel events
void html_event_remove_wheel(reg_id_t id) {

  void *entries = g_html_event.wheel.entries;
  size_t *count = &g_html_event.wheel.count;
  size_t type_size = sizeof(HTMLEventWheel);

  html_event_traverse_remove(entries, count, id, type_size);
}

// key events
void html_event_remove_key_down(reg_id_t id) {

  void *entries = g_html_event.key_down.entries;
  size_t *count = &g_html_event.key_down.count;
  size_t type_size = sizeof(HTMLEventKey);

  html_event_traverse_remove(entries, count, id, type_size);
}
void html_event_remove_key_up(reg_id_t id) {

  void *entries = g_html_event.key_up.entries;
  size_t *count = &g_html_event.key_up.count;
  size_t type_size = sizeof(HTMLEventKey);

  html_event_traverse_remove(entries, count, id, type_size);
}
