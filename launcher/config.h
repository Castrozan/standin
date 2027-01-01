#ifndef CONFIG_H
#define CONFIG_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LONGEST_LIST = 64, LONGEST_CONFIG = 65536, LONGEST_PATH = 4096 };

struct list {
  const char *items[LONGEST_LIST + 1];
  int count;
};

struct rules {
  const char *problem;
  const char *program;
  int is_off;
  int original_for_overlapping_paths;
  int single_run;
  struct list only_with_options;
  struct list only_for_commands;
  struct list options_with_value;
  struct list original_for;
  struct list original_for_under_decimal_comma;
  struct list rejections;
};

static int add_item(struct list *list, const char *item) {
  if (list->count == LONGEST_LIST)
    return 0;
  list->items[list->count++] = item;
  return 1;
}

static int is_yes(const char *value) { return strcmp(value, "yes") == 0; }

static int assign(struct rules *rules, const char *key, const char *value) {
  if (strcmp(key, "program") == 0)
    return (rules->program = value) != NULL;
  if (strcmp(key, "off") == 0)
    return rules->is_off = is_yes(value);
  if (strcmp(key, "original-for-overlapping-paths") == 0)
    return rules->original_for_overlapping_paths = is_yes(value);
  if (strcmp(key, "single-run") == 0)
    return rules->single_run = is_yes(value);
  if (strcmp(key, "only-with-option") == 0)
    return add_item(&rules->only_with_options, value);
  if (strcmp(key, "only-for-command") == 0)
    return add_item(&rules->only_for_commands, value);
  if (strcmp(key, "option-with-value") == 0)
    return add_item(&rules->options_with_value, value);
  if (strcmp(key, "original-for") == 0)
    return add_item(&rules->original_for, value);
  if (strcmp(key, "original-for-under-decimal-comma") == 0)
    return add_item(&rules->original_for_under_decimal_comma, value);
  if (strcmp(key, "rejection") == 0)
    return add_item(&rules->rejections, value);
  return 0;
}

static char *read_config(void) {
  char path[LONGEST_PATH];
  const char *chosen = getenv("STANDIN_CONFIG");
  const char *config_home = getenv("XDG_CONFIG_HOME");
  const char *home = getenv("HOME");
  if (chosen && *chosen)
    snprintf(path, sizeof path, "%s", chosen);
  else if (config_home && *config_home)
    snprintf(path, sizeof path, "%s/standin/config", config_home);
  else
    snprintf(path, sizeof path, "%s/.config/standin/config", home ? home : "");
  FILE *file = fopen(path, "r");
  if (!file)
    return NULL;
  char *text = malloc(LONGEST_CONFIG + 1);
  size_t length = text ? fread(text, 1, LONGEST_CONFIG + 1, file) : 0;
  int is_whole = text && !ferror(file) && length <= LONGEST_CONFIG;
  fclose(file);
  if (!is_whole)
    return NULL;
  text[length] = '\0';
  return text;
}

static int read_line(char *line, const char *name, struct rules *own,
                     struct rules **current) {
  static struct rules another;
  size_t length = strlen(line);
  if (length == 0)
    return 1;
  if (line[0] == '[' && line[length - 1] == ']') {
    line[length - 1] = '\0';
    memset(&another, 0, sizeof another);
    *current = strcmp(line + 1, name) == 0 ? own : &another;
    return 1;
  }
  char *separator = strstr(line, " = ");
  if (!separator)
    return 0;
  *separator = '\0';
  if (!*current)
    return strcmp(line, "off") == 0 && assign(own, line, separator + 3);
  return assign(*current, line, separator + 3);
}

static struct rules rules_for(const char *name) {
  struct rules rules = {0};
  struct rules *current = NULL;
  char *rest = read_config();
  if (!rest)
    return (struct rules){.problem = "the config cannot be read"};
  for (char *line; (line = strsep(&rest, "\n"));)
    if (!read_line(line, name, &rules, &current))
      return (struct rules){.problem = "the config is broken"};
  if (!rules.program)
    rules.problem = "the config has no program for it";
  return rules;
}

#endif
