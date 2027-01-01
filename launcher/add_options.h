#ifndef ADD_OPTIONS_H
#define ADD_OPTIONS_H

#include <fnmatch.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"

static const char *option_after(const struct rules *rules,
                                const char *argument) {
  for (int index = 0; index < rules->add_after.count; index++)
    if (fnmatch(rules->add_after.items[index], argument, 0) == 0)
      return rules->added_options.items[index];
  return NULL;
}

static char **with_added_options(const struct rules *rules, int argument_count,
                                 char **arguments) {
  size_t longest = 2 * (size_t)argument_count + 1;
  char **longer =
      rules->add_after.count ? malloc(longest * sizeof *longer) : NULL;
  if (!longer)
    return arguments;
  char **next = longer;
  int are_options_over = 0;
  for (int index = 0; index < argument_count; index++) {
    *next++ = arguments[index];
    if (index <= rules->arguments_before || are_options_over)
      continue;
    are_options_over = strcmp(arguments[index], "--") == 0;
    const char *option = option_after(rules, arguments[index]);
    if (option)
      *next++ = (char *)option;
  }
  *next = NULL;
  return longer;
}

#endif
