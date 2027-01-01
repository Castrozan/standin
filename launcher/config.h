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
  int arguments_before;
  const char *problem;
  const char *program;
  int is_off;
  int original_for_overlapping_paths;
  int single_run;
  struct list only_with_options;
  struct list only_with_arguments;
  struct list options_with_value;
  struct list add_after;
  struct list added_options;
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

static int add_option_after(struct rules *rules, char *value) {
  char *space = strrchr(value, ' ');
  if (!space || space == value || !space[1])
    return 0;
  *space = '\0';
  return add_item(&rules->add_after, value) &&
         add_item(&rules->added_options, space + 1);
}

static int assign(struct rules *rules, const char *key, char *value) {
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
  if (strcmp(key, "only-with-argument") == 0)
    return add_item(&rules->only_with_arguments, value);
  if (strcmp(key, "option-with-value") == 0)
    return add_item(&rules->options_with_value, value);
  if (strcmp(key, "add-after") == 0)
    return add_option_after(rules, value);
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

static int is_listed(const struct list *list, const char *option) {
  for (int index = 0; index < list->count; index++)
    if (strcmp(list->items[index], option) == 0)
      return 1;
  return 0;
}

static int subcommand_position(const struct list *options_with_value,
                               char **arguments) {
  for (char **argument = arguments + 1; *argument; argument++) {
    if (is_listed(options_with_value, *argument) && argument[1])
      argument++;
    else if ((*argument)[0] != '-')
      return (int)(argument - arguments);
  }
  return 0;
}

struct section {
  const char *command;
  const char *subcommand;
  struct rules rules;
};

struct chosen_rules {
  int is_everything_off;
  int is_for_subcommand;
  struct rules rules;
};

static void open_section(struct section *section, char *name) {
  memset(section, 0, sizeof *section);
  section->command = name;
  char *space = strchr(name, ' ');
  if (!space)
    return;
  *space = '\0';
  section->subcommand = space + 1;
}

static void choose_section(struct chosen_rules *chosen,
                           const struct section *section, char **arguments) {
  if (!section->command || strcmp(section->command, arguments[0]) != 0)
    return;
  int position = 0;
  if (section->subcommand) {
    position =
        subcommand_position(&section->rules.options_with_value, arguments);
    if (!position || strcmp(arguments[position], section->subcommand) != 0)
      return;
  } else if (chosen->is_for_subcommand) {
    return;
  }
  chosen->is_for_subcommand = section->subcommand != NULL;
  chosen->rules = section->rules;
  chosen->rules.arguments_before = position;
}

static int read_line(char *line, struct section *section,
                     struct chosen_rules *chosen, char **arguments) {
  size_t length = strlen(line);
  if (length == 0)
    return 1;
  if (line[0] == '[' && line[length - 1] == ']') {
    line[length - 1] = '\0';
    choose_section(chosen, section, arguments);
    open_section(section, line + 1);
    return 1;
  }
  char *separator = strstr(line, " = ");
  if (!separator)
    return 0;
  *separator = '\0';
  char *value = separator + 3;
  if (!section->command)
    return strcmp(line, "off") == 0 &&
           (chosen->is_everything_off = is_yes(value));
  return assign(&section->rules, line, value);
}

static struct rules rules_for(char **arguments) {
  static struct section section;
  static struct chosen_rules chosen;
  char *rest = read_config();
  if (!rest)
    return (struct rules){.problem = "the config cannot be read"};
  for (char *line; (line = strsep(&rest, "\n"));)
    if (!read_line(line, &section, &chosen, arguments))
      return (struct rules){.problem = "the config is broken"};
  choose_section(&chosen, &section, arguments);
  if (!chosen.rules.program)
    chosen.rules.problem = "the config has no program for it";
  if (chosen.is_everything_off)
    chosen.rules.is_off = 1;
  return chosen.rules;
}

#endif
