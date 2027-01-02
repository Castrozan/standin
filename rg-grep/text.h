#ifndef TEXT_H
#define TEXT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct text {
  char *bytes;
  size_t length;
  size_t capacity;
};

static void refuse(const char *reason) {
  fprintf(stderr, "rg-grep: unsupported %s\n", reason);
  exit(2);
}

static void *grown(void *memory, size_t size) {
  void *larger = realloc(memory, size);
  if (!larger)
    refuse("size");
  return larger;
}

static void append_bytes(struct text *text, const char *bytes, size_t length) {
  if (text->length + length + 1 > text->capacity) {
    text->capacity = 2 * (text->length + length + 1);
    text->bytes = grown(text->bytes, text->capacity);
  }
  memcpy(text->bytes + text->length, bytes, length);
  text->length += length;
  text->bytes[text->length] = '\0';
}

static void append(struct text *text, const char *string) {
  append_bytes(text, string, strlen(string));
}

static void append_literal(struct text *text, char byte) {
  if (strchr("\\.+*?()|[]{}^$#&-~", byte))
    append(text, "\\");
  append_bytes(text, &byte, 1);
}

#endif
