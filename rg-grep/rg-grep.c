#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "options.h"
#include "pattern.h"
#include "private_folders.h"

#ifndef RIPGREP
#define RIPGREP "rg"
#endif

enum { PARALLEL_FROM_BYTES = 64 * 1024 * 1024 };

static void add_lines(struct strings *lines, char *text) {
  for (char *line; (line = strsep(&text, "\n"));)
    add(lines, line);
}

static void add_file_lines(struct strings *lines, const char *path) {
  int file = strcmp(path, "-") == 0 ? STDIN_FILENO : open(path, O_RDONLY);
  if (file < 0)
    refuse("pattern file");
  struct text content = {0};
  char chunk[4096];
  ssize_t count;
  while ((count = read(file, chunk, sizeof chunk)) > 0)
    append_bytes(&content, chunk, (size_t)count);
  if (count < 0 || (content.bytes && strlen(content.bytes) != content.length))
    refuse("pattern file");
  if (content.length == 0)
    return;
  if (content.bytes[content.length - 1] == '\n')
    content.bytes[content.length - 1] = '\0';
  add_lines(lines, content.bytes);
}

static struct strings pattern_lines(const struct options *options) {
  struct strings lines = {0};
  for (size_t index = 0; index < options->patterns.count; index++)
    add_lines(&lines, strdup(options->patterns.items[index]));
  for (size_t index = 0; index < options->pattern_files.count; index++)
    add_file_lines(&lines, options->pattern_files.items[index]);
  return lines;
}

static void add_fixed_strings(const struct strings *lines,
                              struct strings *command) {
  struct branches strings = {0};
  for (size_t index = 0; index < lines->count; index++) {
    struct branch string = {.longest = (double)strlen(lines->items[index])};
    append(&string.text, lines->items[index]);
    add_branch(&strings, string);
  }
  put_longest_first(&strings);
  add(command, "--fixed-strings");
  for (size_t index = 0; index < strings.count; index++) {
    add(command, "--regexp");
    add(command, strings.items[index].text.bytes);
  }
}

static void add_perl_pattern(const struct options *options,
                             struct strings *command) {
  if (options->patterns.count != 1 || options->pattern_files.count > 0)
    refuse("number of Perl patterns");
  const char *pattern = options->patterns.items[0];
  int has_literal_angle = strstr(pattern, "\\<") || strstr(pattern, "\\>");
  add(command, has_literal_angle ? "--engine=pcre2" : "--engine=auto");
  add(command, "--regexp");
  add(command, pattern);
}

static void add_translated_patterns(const struct options *options,
                                    const struct strings *lines,
                                    struct strings *command) {
  struct branches branches = {0};
  for (size_t index = 0; index < lines->count; index++) {
    struct pattern pattern = {
        .rest = lines->items[index],
        .is_extended = options->syntax == 'E',
        .has_backreference = has_backreference(lines->items[index]),
    };
    if (pattern.has_backreference) {
      if (lines->count > 1)
        refuse("number of patterns with a backreference");
      add(command, "--engine=pcre2");
    }
    add_branch(&branches, translated_alternation(&pattern, 0));
  }
  put_longest_first(&branches);
  struct branch whole = joined(&branches);
  if (options->only_matching && !whole.is_never_empty)
    refuse("empty match");
  add(command, "--regexp");
  add(command, whole.text.bytes);
}

static void add_patterns(const struct options *options,
                         struct strings *command) {
  if (options->syntax == 'P') {
    add_perl_pattern(options, command);
    return;
  }
  struct strings lines = pattern_lines(options);
  if (lines.count == 0)
    refuse("empty pattern file");
  if (options->syntax == 'F')
    add_fixed_strings(&lines, command);
  else
    add_translated_patterns(options, &lines, command);
}

static void add_glob(struct strings *command, const char *before,
                     const char *name, const char *after) {
  size_t length = strlen(name);
  while (length > 1 && name[length - 1] == '/')
    length--;
  if (memchr(name, '/', length))
    return;
  struct text glob = {0};
  append(&glob, "--glob=");
  append(&glob, before);
  append_bytes(&glob, name, length);
  append(&glob, after);
  add(command, glob.bytes);
}

static void add_globs(const struct options *options, struct strings *command) {
  for (size_t index = 0; index < options->included.count; index++)
    add_glob(command, "", options->included.items[index], "");
  for (size_t index = 0; index < options->excluded.count; index++)
    add_glob(command, "!", options->excluded.items[index], "");
  for (size_t index = 0; index < options->excluded_directories.count; index++)
    add_glob(command, "!", options->excluded_directories.items[index], "/");
}

static void add_output_options(const struct options *options,
                               struct strings *command) {
  if (options->inverts && options->only_matching)
    refuse("inverted only-matching");
  if (options->is_quiet) {
    add(command, "--quiet");
  } else if (options->lists_files) {
    add(command, "--files-with-matches");
  } else if (options->counts) {
    add(command, "--count");
    add(command, "--include-zero");
  } else if (options->only_matching) {
    add(command, "--only-matching");
  } else {
    if (options->after) {
      add(command, "--after-context");
      add(command, options->after);
    }
    if (options->before) {
      add(command, "--before-context");
      add(command, options->before);
    }
  }
}

static void report_directory(const struct options *options, const char *path) {
  if (!options->are_directories_skipped)
    fprintf(stderr, "grep: %s: Is a directory\n", path);
}

static void add_files(const struct options *options, struct strings *command) {
  struct strings files = {0};
  off_t size = 0;
  int has_folder = options->is_recursive && options->files.count == 0;
  int reads_input = !options->is_recursive && options->files.count == 0;
  for (size_t index = 0; index < options->files.count; index++) {
    const char *path = options->files.items[index];
    struct stat status;
    int is_input = strcmp(path, "-") == 0;
    int is_found = !is_input && stat(path, &status) == 0;
    int is_folder = is_found && S_ISDIR(status.st_mode);
    reads_input = reads_input || is_input;
    has_folder = has_folder || is_folder;
    size += is_found ? status.st_size : 0;
    if (is_folder && !options->is_recursive)
      report_directory(options, path);
    else
      add(&files, path);
  }
  if (options->files.count > 0 && files.count == 0)
    exit(options->are_directories_skipped ? 1 : 2);
  int has_names = options->file_names
                      ? options->file_names == 'H'
                      : options->files.count > 1 ||
                            (options->is_recursive && has_folder);
  if (reads_input && (has_names || options->lists_files) && !options->is_quiet)
    refuse("name for standard input");
  add(command, has_names ? "--with-filename" : "--no-filename");
  if (!options->is_recursive && (!has_names || size < PARALLEL_FROM_BYTES))
    add(command, "--threads=1");
  add(command, "--");
  if (options->files.count == 0 && !options->is_recursive)
    add(command, "-");
  for (size_t index = 0; index < files.count; index++)
    add(command, files.items[index]);
}

static void search_folder_instead_of_input(void) {
  int nothing = open("/dev/null", O_RDONLY);
  if (nothing >= 0)
    dup2(nothing, STDIN_FILENO);
}

int main(int argument_count, char **arguments) {
  (void)argument_count;
  struct options options = read_options(arguments);
  struct strings command = {0};
  add(&command, "rg");
  add(&command, "--no-config");
  add(&command, "--no-ignore");
  add(&command, "--hidden");
  add(&command, "--no-heading");
  add(&command, "--no-line-number");
  add(&command, "--color");
  add(&command, options.color);
  add(&command, "--regex-size-limit=1G");
  add(&command, "--dfa-size-limit=1G");
  add(&command, options.ignores_case ? "--ignore-case" : "--case-sensitive");
  if (options.are_binaries_text)
    add(&command, "--text");
  else if (!options.are_binaries_skipped)
    add(&command, "--binary");
  if (options.follows_links)
    add(&command, "--follow");
  for (size_t index = 0; index < options.passed_on.count; index++)
    add(&command, options.passed_on.items[index]);
  add_output_options(&options, &command);
  add_patterns(&options, &command);
  add_globs(&options, &command);
  skip_private_folders(&options, &command);
  add_files(&options, &command);
  if (options.is_recursive && options.files.count == 0)
    search_folder_instead_of_input();
  execvp(RIPGREP, command.items);
  fprintf(stderr, "rg-grep: unsupported without rg: %s\n", strerror(errno));
  return 2;
}
