#ifndef PRIVATE_FOLDERS_H
#define PRIVATE_FOLDERS_H

#include <limits.h>
#include <unistd.h>

#include "options.h"

#ifdef __APPLE__
enum { IS_MAC = 1 };
#else
enum { IS_MAC = 0 };
#endif

static int holds(const char *folder, const char *path) {
  size_t length = strlen(folder);
  if (length > 0 && folder[length - 1] == '/')
    length--;
  return strncmp(folder, path, length) == 0 &&
         (path[length] == '/' || path[length] == '\0');
}

static int reaches_private_folders(const struct options *options,
                                   const char *library) {
  char folder[PATH_MAX];
  if (options->files.count == 0)
    return realpath(".", folder) && holds(folder, library);
  int is_reached = 0;
  for (size_t index = 0; index < options->files.count; index++) {
    if (strstr(options->files.items[index], "Containers"))
      return 0;
    if (realpath(options->files.items[index], folder) && holds(folder, library))
      is_reached = 1;
  }
  return is_reached;
}

static void skip_private_folders(const struct options *options,
                                 struct strings *command) {
  const char *home = getenv("HOME");
  if (!IS_MAC || !home || !options->is_recursive)
    return;
  struct text library = {0};
  append(&library, home);
  append(&library, "/Library");
  if (!reaches_private_folders(options, library.bytes))
    return;
  add(command, "--glob=!**/Library/Containers");
  add(command, "--glob=!**/Library/Group Containers");
  char folder[PATH_MAX];
  if (realpath(".", folder) && strcmp(folder, library.bytes) == 0) {
    add(command, "--glob=!/Containers");
    add(command, "--glob=!/Group Containers");
  }
  fputs("grep: skips ~/Library/Containers and ~/Library/Group Containers "
        "(data from other apps). To search one, give its path.\n",
        stderr);
}

#endif
