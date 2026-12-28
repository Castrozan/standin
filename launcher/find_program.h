#ifndef FIND_PROGRAM_H
#define FIND_PROGRAM_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "config.h"

static const char *name_in(const char *path) {
  const char *slash = strrchr(path, '/');
  return slash ? slash + 1 : path;
}

static int is_program(const char *path) {
  struct stat status;
  return stat(path, &status) == 0 && S_ISREG(status.st_mode) &&
         access(path, X_OK) == 0;
}

static int is_a_launcher(const char *path) {
  char *target = realpath(path, NULL);
  int is_launcher = target && strcmp(name_in(target), "standin-launcher") == 0;
  free(target);
  return is_launcher;
}

static char *find_program(const char *name) {
  char path[LONGEST_PATH];
  if (strchr(name, '/'))
    return is_program(name) && !is_a_launcher(name) ? strdup(name) : NULL;
  const char *directories = getenv("PATH");
  char *rest = strdup(directories ? directories : "/usr/bin:/bin");
  for (char *directory; (directory = strsep(&rest, ":"));) {
    if (!*directory)
      continue;
    snprintf(path, sizeof path, "%s/%s", directory, name);
    if (is_program(path) && !is_a_launcher(path))
      return strdup(path);
  }
  return NULL;
}

#endif
