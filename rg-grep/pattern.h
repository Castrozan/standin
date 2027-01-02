#ifndef PATTERN_H
#define PATTERN_H

#include <ctype.h>

#include "bracket.h"

static const double UNLIMITED = 1e9;

struct branch {
  struct text text;
  double longest;
  int is_never_empty;
};

struct branches {
  struct branch *items;
  size_t count;
};

struct pattern {
  const char *rest;
  int is_extended;
  int has_backreference;
};

static int has_backreference(const char *pattern) {
  for (; *pattern; pattern++)
    if (*pattern == '\\' && *++pattern >= '1' && *pattern <= '9')
      return 1;
    else if (!*pattern)
      return 0;
  return 0;
}

static int is_operator(const struct pattern *pattern, const char *at,
                       char operator) {
  if (pattern->is_extended)
    return *at == operator;
  return *at == '\\' && at[1] == operator;
}

static int operator_length(const struct pattern *pattern) {
  return pattern->is_extended ? 1 : 2;
}

static void add_branch(struct branches *branches, struct branch branch) {
  branches->items =
      grown(branches->items, (branches->count + 1) * sizeof(struct branch));
  branches->items[branches->count++] = branch;
}

static void put_longest_first(struct branches *branches) {
  for (size_t index = 1; index < branches->count; index++) {
    struct branch moved = branches->items[index];
    size_t place = index;
    for (; place > 0 && branches->items[place - 1].longest < moved.longest;
         place--)
      branches->items[place] = branches->items[place - 1];
    branches->items[place] = moved;
  }
}

static struct branch joined(const struct branches *branches) {
  struct branch whole = {.is_never_empty = 1};
  append(&whole.text, "");
  for (size_t index = 0; index < branches->count; index++) {
    if (index > 0)
      append(&whole.text, "|");
    append(&whole.text, branches->items[index].text.bytes);
    if (!branches->items[index].is_never_empty)
      whole.is_never_empty = 0;
    if (branches->items[index].longest > whole.longest)
      whole.longest = branches->items[index].longest;
  }
  return whole;
}

static const char *interval_end(const struct pattern *pattern,
                                const char *input, struct text *interval,
                                int *needs_one, double *most) {
  const char *digits = input;
  while (isdigit((unsigned char)*input))
    input++;
  int has_least = input > digits;
  append(interval, "{");
  append_bytes(interval, has_least ? digits : "0",
               has_least ? (size_t)(input - digits) : 1);
  *most = atof(digits);
  *needs_one = atof(digits) > 0;
  if (*input == ',') {
    const char *limit = ++input;
    while (isdigit((unsigned char)*input))
      input++;
    append(interval, ",");
    append_bytes(interval, limit, (size_t)(input - limit));
    *most = input > limit ? atof(limit) : UNLIMITED;
    has_least = has_least || input > limit;
  }
  append(interval, "}");
  if (!has_least || !is_operator(pattern, input, '}'))
    return NULL;
  return input + operator_length(pattern);
}

static int append_repetition(struct pattern *pattern, struct text *output,
                             int *needs_one, double *most) {
  const char *input = pattern->rest;
  *needs_one = 0;
  if (*input == '*') {
    append(output, "*");
    *most = UNLIMITED;
    pattern->rest = input + 1;
    return 1;
  }
  int length = operator_length(pattern);
  if (is_operator(pattern, input, '+') || is_operator(pattern, input, '?')) {
    char operator = input[length - 1];
    append_bytes(output, &operator, 1);
    *most = operator == '+' ? UNLIMITED : 1;
    *needs_one = operator == '+';
    pattern->rest = input + length;
    return 1;
  }
  if (is_operator(pattern, input, '{')) {
    struct text interval = {0};
    const char *end =
        interval_end(pattern, input + length, &interval, needs_one, most);
    if (end) {
      append(output, interval.bytes);
      pattern->rest = end;
      return 1;
    }
    if (!pattern->is_extended)
      refuse("interval");
  }
  return 0;
}

static void append_escape(struct pattern *pattern, struct text *output) {
  char escaped = pattern->rest[1];
  if (!escaped)
    refuse("trailing backslash");
  pattern->rest += 2;
  int is_backreference = escaped >= '1' && escaped <= '9';
  if (strchr("wWsSbBtnr", escaped) || is_backreference) {
    append(output, "\\");
    append_bytes(output, &escaped, 1);
  } else if (escaped == 'd') {
    append(output, "[0-9]");
  } else if (escaped == 'D') {
    append(output, "[^0-9]");
  } else if (escaped == '<') {
    append(output, pattern->has_backreference ? "\\b(?=\\w)" : "\\b{start}");
  } else if (escaped == '>') {
    append(output, pattern->has_backreference ? "\\b(?<=\\w)" : "\\b{end}");
  } else if (escaped == '`') {
    append(output, "^");
  } else if (escaped == '\'') {
    append(output, "$");
  } else {
    append_literal(output, escaped);
  }
}

static int ends_branch(const struct pattern *pattern, const char *at,
                       int depth) {
  return !*at || is_operator(pattern, at, '|') ||
         (depth > 0 && is_operator(pattern, at, ')'));
}

static struct branch translated_alternation(struct pattern *pattern, int depth);

static struct branch append_group(struct pattern *pattern,
                                  struct text *output, int depth) {
  pattern->rest += operator_length(pattern);
  struct branch group = translated_alternation(pattern, depth + 1);
  if (!is_operator(pattern, pattern->rest, ')'))
    refuse("unclosed group");
  pattern->rest += operator_length(pattern);
  append(output, "(");
  append(output, group.text.bytes);
  append(output, ")");
  return group;
}

static struct branch append_atom(struct pattern *pattern, struct text *output,
                                 int depth) {
  struct branch atom = {.longest = 1, .is_never_empty = 1};
  const char *input = pattern->rest;
  if (is_operator(pattern, input, '('))
    return append_group(pattern, output, depth);
  if (is_operator(pattern, input, ')'))
    refuse("unopened group");
  if (*input == '[') {
    pattern->rest = append_bracket(output, input);
  } else if (*input == '\\') {
    append_escape(pattern, output);
    if (strchr("bB<>`'", input[1]))
      return (struct branch){0};
    if (input[1] >= '1' && input[1] <= '9')
      return (struct branch){.longest = UNLIMITED};
  } else if (*input == '.') {
    append(output, ".");
    pattern->rest++;
  } else {
    append_literal(output, *input);
    pattern->rest++;
  }
  return atom;
}

static int append_anchor(struct pattern *pattern, struct text *output,
                         int is_at_start, int depth) {
  const char *input = pattern->rest;
  int is_start = *input == '^' && (pattern->is_extended || is_at_start);
  int is_end = *input == '$' && (pattern->is_extended ||
                                 ends_branch(pattern, input + 1, depth));
  if (!is_start && !is_end)
    return 0;
  append_bytes(output, input, 1);
  pattern->rest++;
  return 1;
}

static struct branch translated_branch(struct pattern *pattern, int depth) {
  struct branch branch = {0};
  append(&branch.text, "");
  int is_at_start = 1;
  int is_after_anchor = 0;
  while (!ends_branch(pattern, pattern->rest, depth)) {
    if (append_anchor(pattern, &branch.text, is_at_start && !is_after_anchor,
                      depth)) {
      is_after_anchor = 1;
      continue;
    }
    struct branch atom = {.longest = 1, .is_never_empty = 1};
    double most;
    int needs_one;
    if (is_at_start && *pattern->rest == '*' && !pattern->is_extended) {
      append(&branch.text, "\\*");
      pattern->rest++;
    } else {
      struct text unused = {0};
      if (is_at_start &&
          append_repetition(pattern, &unused, &needs_one, &most))
        refuse("leading repetition");
      atom = append_atom(pattern, &branch.text, depth);
    }
    is_at_start = 0;
    for (int count = 0;
         append_repetition(pattern, &branch.text, &needs_one, &most);
         count++) {
      if (count > 0 && !pattern->is_extended)
        refuse("repeated repetition");
      if (count == 0) {
        atom.longest *= most;
        atom.is_never_empty = atom.is_never_empty && needs_one;
      }
    }
    branch.longest += atom.longest;
    branch.is_never_empty = branch.is_never_empty || atom.is_never_empty;
  }
  return branch;
}

static struct branch translated_alternation(struct pattern *pattern,
                                            int depth) {
  struct branches branches = {0};
  for (;;) {
    add_branch(&branches, translated_branch(pattern, depth));
    if (!is_operator(pattern, pattern->rest, '|'))
      break;
    pattern->rest += operator_length(pattern);
  }
  if (!pattern->has_backreference)
    put_longest_first(&branches);
  return joined(&branches);
}

#endif
