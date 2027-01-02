#ifndef OPTIONS_H
#define OPTIONS_H

#include "text.h"

struct strings {
  char **items;
  size_t count;
};

struct options {
  struct strings patterns;
  struct strings pattern_files;
  struct strings files;
  struct strings included;
  struct strings excluded;
  struct strings excluded_directories;
  struct strings passed_on;
  const char *after;
  const char *before;
  const char *color;
  char syntax;
  char file_names;
  int are_binaries_skipped;
  int are_binaries_text;
  int are_directories_skipped;
  int counts;
  int follows_links;
  int ignores_case;
  int inverts;
  int is_quiet;
  int is_recursive;
  int lists_files;
  int only_matching;
};

static const struct {
  const char *name;
  char letter;
  char value;
} LONG_OPTIONS[] = {
    {"regexp", 'e', 1},
    {"file", 'f', 1},
    {"after-context", 'A', 1},
    {"before-context", 'B', 1},
    {"context", 'C', 1},
    {"max-count", 'm', 1},
    {"directories", 'd', 1},
    {"include", 1, 1},
    {"exclude", 2, 1},
    {"exclude-dir", 3, 1},
    {"binary-files", 4, 1},
    {"color", 5, 2},
    {"colour", 5, 2},
    {"line-buffered", 6, 0},
    {"no-ignore-case", 7, 0},
    {"ignore-case", 'i', 0},
    {"word-regexp", 'w', 0},
    {"line-regexp", 'x', 0},
    {"null-data", 'z', 0},
    {"no-messages", 's', 0},
    {"invert-match", 'v', 0},
    {"byte-offset", 'b', 0},
    {"line-number", 'n', 0},
    {"with-filename", 'H', 0},
    {"no-filename", 'h', 0},
    {"only-matching", 'o', 0},
    {"quiet", 'q', 0},
    {"silent", 'q', 0},
    {"text", 'a', 0},
    {"recursive", 'r', 0},
    {"dereference-recursive", 'R', 0},
    {"files-with-matches", 'l', 0},
    {"count", 'c', 0},
    {"null", 'Z', 0},
    {"extended-regexp", 'E', 0},
    {"fixed-strings", 'F', 0},
    {"basic-regexp", 'G', 0},
    {"perl-regexp", 'P', 0},
};

static void add(struct strings *strings, const char *string) {
  strings->items =
      grown(strings->items, (strings->count + 2) * sizeof(char *));
  strings->items[strings->count++] = (char *)string;
  strings->items[strings->count] = NULL;
}

static const char *number(const char *value) {
  if (!*value || strspn(value, "0123456789") != strlen(value))
    refuse("number");
  return value;
}

static void set_binary_files(struct options *options, const char *value) {
  options->are_binaries_text = strcmp(value, "text") == 0;
  options->are_binaries_skipped = strcmp(value, "without-match") == 0;
  if (!options->are_binaries_text && !options->are_binaries_skipped &&
      strcmp(value, "binary") != 0)
    refuse("binary-files value");
}

static void set_directories(struct options *options, const char *value) {
  options->is_recursive = strcmp(value, "recurse") == 0;
  options->are_directories_skipped = strcmp(value, "skip") == 0;
  if (!options->is_recursive && !options->are_directories_skipped &&
      strcmp(value, "read") != 0)
    refuse("directories value");
}

static void set_valued_option(struct options *options, char letter,
                              const char *value) {
  switch (letter) {
  case 'e':
    add(&options->patterns, value);
    break;
  case 'f':
    add(&options->pattern_files, value);
    break;
  case 'A':
    options->after = number(value);
    break;
  case 'B':
    options->before = number(value);
    break;
  case 'C':
    options->after = options->before = number(value);
    break;
  case 'm':
    add(&options->passed_on, "--max-count");
    add(&options->passed_on, number(value));
    break;
  case 'd':
    set_directories(options, value);
    break;
  case 1:
    add(&options->included, value);
    break;
  case 2:
    add(&options->excluded, value);
    break;
  case 3:
    add(&options->excluded_directories, value);
    break;
  case 4:
    set_binary_files(options, value);
    break;
  case 5:
    options->color = value;
    break;
  }
}

static void set_option(struct options *options, char letter) {
  switch (letter) {
  case 'E':
  case 'F':
  case 'G':
  case 'P':
    options->syntax = letter;
    break;
  case 'H':
  case 'h':
    options->file_names = letter;
    break;
  case 'I':
    options->are_binaries_skipped = 1;
    break;
  case 'a':
    options->are_binaries_text = 1;
    break;
  case 'R':
    options->follows_links = 1;
    options->is_recursive = 1;
    break;
  case 'r':
    options->is_recursive = 1;
    break;
  case 'c':
    options->counts = 1;
    break;
  case 'l':
    options->lists_files = 1;
    break;
  case 'o':
    options->only_matching = 1;
    break;
  case 'q':
    options->is_quiet = 1;
    break;
  case 'i':
  case 'y':
    options->ignores_case = 1;
    break;
  case 7:
    options->ignores_case = 0;
    break;
  case 'v':
    options->inverts = 1;
    add(&options->passed_on, "--invert-match");
    break;
  case 'w':
    add(&options->passed_on, "--word-regexp");
    break;
  case 'x':
    add(&options->passed_on, "--line-regexp");
    break;
  case 'n':
    add(&options->passed_on, "--line-number");
    break;
  case 'b':
    add(&options->passed_on, "--byte-offset");
    break;
  case 's':
    add(&options->passed_on, "--no-messages");
    break;
  case 'z':
    add(&options->passed_on, "--null-data");
    break;
  case 'Z':
    add(&options->passed_on, "--null");
    break;
  case 6:
    add(&options->passed_on, "--line-buffered");
    break;
  case 'U':
    break;
  default:
    refuse("option");
  }
}

static char **read_long_option(struct options *options, char **argument) {
  const char *name = *argument + 2;
  size_t length = strcspn(name, "=");
  const char *value = name[length] ? name + length + 1 : NULL;
  size_t count = sizeof LONG_OPTIONS / sizeof *LONG_OPTIONS;
  for (size_t index = 0; index < count; index++) {
    const char *known = LONG_OPTIONS[index].name;
    if (strlen(known) != length || strncmp(known, name, length) != 0)
      continue;
    if (LONG_OPTIONS[index].value == 0) {
      if (value)
        refuse("option value");
      set_option(options, LONG_OPTIONS[index].letter);
      return argument;
    }
    if (!value && LONG_OPTIONS[index].value == 2)
      value = "auto";
    if (!value && !(value = *++argument))
      refuse("missing value");
    set_valued_option(options, LONG_OPTIONS[index].letter, value);
    return argument;
  }
  refuse("option");
  return argument;
}

static char **read_short_options(struct options *options, char **argument) {
  for (const char *letter = *argument + 1; *letter; letter++) {
    size_t digits = strspn(letter, "0123456789");
    if (digits > 0) {
      struct text lines = {0};
      append_bytes(&lines, letter, digits);
      set_valued_option(options, 'C', lines.bytes);
      letter += digits - 1;
    } else if (strchr("efABCmd", *letter)) {
      const char *value = letter[1] ? letter + 1 : *++argument;
      if (!value)
        refuse("missing value");
      set_valued_option(options, *letter, value);
      return argument;
    } else {
      set_option(options, *letter);
    }
  }
  return argument;
}

static struct options read_options(char **arguments) {
  struct options options = {.syntax = 'G', .color = "never"};
  int are_options_over = 0;
  for (char **argument = arguments + 1; *argument; argument++) {
    if (are_options_over || (*argument)[0] != '-' || !(*argument)[1])
      add(&options.files, *argument);
    else if (strcmp(*argument, "--") == 0)
      are_options_over = 1;
    else if ((*argument)[1] == '-')
      argument = read_long_option(&options, argument);
    else
      argument = read_short_options(&options, argument);
  }
  if (options.patterns.count + options.pattern_files.count == 0) {
    if (options.files.count == 0)
      refuse("missing pattern");
    add(&options.patterns, options.files.items[0]);
    options.files.items++;
    options.files.count--;
  }
  return options;
}

#endif
