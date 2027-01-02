#ifndef BRACKET_H
#define BRACKET_H

#include "text.h"

static const struct {
  const char *name;
  const char *translation;
} CHARACTER_CLASSES[] = {
    {"[:alpha:]", "\\p{L}"},     {"[:lower:]", "\\p{Ll}"},
    {"[:upper:]", "\\p{Lu}"},    {"[:alnum:]", "\\p{L}\\p{Nd}"},
    {"[:digit:]", "0-9"},        {"[:space:]", "\\s"},
    {"[:blank:]", " \\t"},       {"[:punct:]", "[:punct:]"},
    {"[:xdigit:]", "0-9A-Fa-f"}, {"[:cntrl:]", "[:cntrl:]"},
    {"[:print:]", "[:print:]"},  {"[:graph:]", "[:graph:]"},
};

static const char *append_character_class(struct text *output,
                                          const char *input) {
  size_t count = sizeof CHARACTER_CLASSES / sizeof *CHARACTER_CLASSES;
  for (size_t index = 0; index < count; index++) {
    const char *name = CHARACTER_CLASSES[index].name;
    if (strncmp(input, name, strlen(name)) == 0) {
      append(output, CHARACTER_CLASSES[index].translation);
      return input + strlen(name);
    }
  }
  refuse("character class");
  return input;
}

static const char *append_bracket(struct text *output, const char *input) {
  append(output, "[");
  input++;
  if (*input == '^') {
    append(output, "^");
    input++;
  }
  for (const char *first = input; *input != ']' || input == first;) {
    if (!*input)
      refuse("unclosed bracket");
    if (*input == '[' && input[1] && strchr(":.=", input[1])) {
      input = append_character_class(output, input);
    } else if (*input == '\\' && input[1] && strchr("wWsSdDntr", input[1])) {
      append_bytes(output, input, 2);
      input += 2;
    } else if (*input == '-' && input != first && input[1] != ']') {
      append(output, "-");
      input++;
    } else {
      append_literal(output, *input++);
    }
  }
  append(output, "]");
  return input + 1;
}

#endif
