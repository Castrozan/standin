#ifndef CHOOSE_PROGRAM_H
#define CHOOSE_PROGRAM_H

#include <fnmatch.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "overlapping_paths.h"

struct reason_for_original {
  const char *text;
  const char *argument;
};

static int is_set(const char *variable) {
  const char *value = getenv(variable);
  return value && strcmp(value, "1") == 0;
}

static int matches_any(const char *const *patterns, const char *argument) {
  for (; *patterns; patterns++)
    if (fnmatch(*patterns, argument, 0) == 0)
      return 1;
  return 0;
}

static int uses_decimal_comma(void) {
  setlocale(LC_NUMERIC, "");
  return strcmp(localeconv()->decimal_point, ".") != 0;
}

static int is_listed(const struct list *list, const char *option) {
  for (int index = 0; index < list->count; index++)
    if (strcmp(list->items[index], option) == 0)
      return 1;
  return 0;
}

static const char *command_in(const struct list *options_with_value,
                              char **arguments) {
  for (char **argument = arguments + 1; *argument; argument++) {
    if (is_listed(options_with_value, *argument) && argument[1])
      argument++;
    else if ((*argument)[0] != '-')
      return *argument;
  }
  return NULL;
}

static int runs_listed_command(const struct rules *rules, char **arguments) {
  const char *command = command_in(&rules->options_with_value, arguments);
  return command && is_listed(&rules->only_for_commands, command);
}

static int has_one_listed_option(const struct list *list, char **arguments) {
  int option_count = 0;
  for (char **argument = arguments + 1; *argument; argument++) {
    if ((*argument)[0] != '-')
      continue;
    if (!is_listed(list, *argument))
      return 0;
    option_count++;
  }
  return option_count == 1;
}

static struct reason_for_original
reason_in_arguments(const struct rules *rules, char **arguments) {
  for (char **argument = arguments + 1; *argument; argument++) {
    if (matches_any(rules->original_for.items, *argument))
      return (struct reason_for_original){"original-for", *argument};
    if (matches_any(rules->original_for_under_decimal_comma.items, *argument) &&
        uses_decimal_comma())
      return (struct reason_for_original){"original-for-under-decimal-comma",
                                          *argument};
  }
  return (struct reason_for_original){NULL, NULL};
}

static struct reason_for_original
find_reason_for_original(const struct rules *rules, int argument_count,
                         char **arguments) {
  if (is_set("STANDIN_OFF"))
    return (struct reason_for_original){"STANDIN_OFF", NULL};
  if (rules->is_off)
    return (struct reason_for_original){"off", NULL};
  if (rules->problem)
    return (struct reason_for_original){rules->problem, NULL};
  if (rules->only_with_options.count &&
      !has_one_listed_option(&rules->only_with_options, arguments))
    return (struct reason_for_original){"only-with-option", NULL};
  if (rules->only_for_commands.count && !runs_listed_command(rules, arguments))
    return (struct reason_for_original){"only-for-command", NULL};
  struct reason_for_original reason = reason_in_arguments(rules, arguments);
  if (!reason.text && rules->original_for_overlapping_paths &&
      have_overlapping_paths(argument_count, arguments))
    reason.text = "original-for-overlapping-paths";
  return reason;
}

#endif
