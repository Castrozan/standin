#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

#include "add_options.h"
#include "choose_program.h"
#include "config.h"
#include "find_program.h"
#include "held_errors.h"

extern char **environ;

enum { USAGE_ERROR = 2, GIT_FATAL_ERROR = 128, GIT_USAGE_ERROR = 129 };

static volatile sig_atomic_t replacement_process = 0;

static void forward_signal(int signal_number) {
  if (replacement_process > 0)
    kill((pid_t)replacement_process, signal_number);
}

static void run_original(char **arguments) {
  const char *original = find_program(arguments[0]);
  if (original)
    execv(original, arguments);
  fprintf(stderr, "%s: the original program cannot run\n", arguments[0]);
  _exit(127);
}

static pid_t start_replacement(const char *program, char **arguments,
                               int errors[2]) {
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions, errors[1], STDERR_FILENO);
  posix_spawn_file_actions_addclose(&actions, errors[1]);
  char *original_name = arguments[0];
  arguments[0] = (char *)name_in(program);
  setenv("STANDIN_OFF", "1", 1);
  pid_t child;
  int failure =
      posix_spawn(&child, program, &actions, NULL, arguments, environ);
  unsetenv("STANDIN_OFF");
  arguments[0] = original_name;
  posix_spawn_file_actions_destroy(&actions);
  return failure ? -1 : child;
}

static void become_replacement(const char *program, char **arguments) {
  char *original_name = arguments[0];
  arguments[0] = (char *)name_in(program);
  execv(program, arguments);
  arguments[0] = original_name;
}

static void handle_stop_signals(void (*handler)(int)) {
  signal(SIGTERM, handler);
  signal(SIGINT, handler);
  signal(SIGHUP, handler);
}

static int wait_for(pid_t child) {
  int status = 0;
  while (waitpid(child, &status, 0) < 0 && errno == EINTR)
    ;
  return status;
}

static int supervise(pid_t child, int errors, struct held_errors *held) {
  replacement_process = child;
  handle_stop_signals(forward_signal);
  relay_errors(errors, held);
  int status = wait_for(child);
  replacement_process = 0;
  handle_stop_signals(SIG_DFL);
  return status;
}

static int refuses_command_line(int exit_code) {
  return exit_code == USAGE_ERROR || exit_code == GIT_FATAL_ERROR ||
         exit_code == GIT_USAGE_ERROR;
}

static int was_rejected(const struct held_errors *held, int status) {
  return held->length > 0 && WIFEXITED(status) &&
         refuses_command_line(WEXITSTATUS(status));
}

static int has_crashed(int status) {
  if (!WIFSIGNALED(status))
    return 0;
  switch (WTERMSIG(status)) {
  case SIGABRT:
  case SIGBUS:
  case SIGILL:
  case SIGSEGV:
  case SIGSYS:
  case SIGTRAP:
    return 1;
  default:
    return 0;
  }
}

static int end_like_replacement(int status) {
  if (WIFSIGNALED(status)) {
    signal(WTERMSIG(status), SIG_DFL);
    raise(WTERMSIG(status));
  }
  return WEXITSTATUS(status);
}

static int explain(const char *name, const char *program,
                   struct reason_for_original reason) {
  if (!reason.text) {
    printf("replacement\t%s\n", program);
    return 0;
  }
  const char *original = find_program(name);
  printf("original\t%s\t%s", original ? original : "nothing", reason.text);
  if (reason.argument)
    printf(" matches %s", reason.argument);
  putchar('\n');
  return 0;
}

int main(int argument_count, char **arguments) {
  arguments[0] = (char *)name_in(arguments[0]);
  struct rules rules = rules_for(arguments);
  struct reason_for_original reason =
      find_reason_for_original(&rules, argument_count, arguments);
  const char *program = reason.text ? NULL : find_program(rules.program);
  if (!reason.text && !program)
    reason.text = "its program is not on PATH";
  if (is_set("STANDIN_EXPLAIN"))
    return explain(arguments[0], program, reason);
  char **longer = with_added_options(&rules, argument_count, arguments);
  if (!reason.text && rules.single_run) {
    become_replacement(program, longer);
    run_original(arguments);
  }
  int errors[2];
  if (reason.text || pipe(errors) != 0)
    run_original(arguments);
  fcntl(errors[0], F_SETFD, FD_CLOEXEC);
  pid_t child = start_replacement(program, longer, errors);
  if (child < 0)
    run_original(arguments);
  close(errors[1]);
  struct held_errors held = {.rejections = rules.rejections.items};
  int status = supervise(child, errors[0], &held);
  if (was_rejected(&held, status) || has_crashed(status))
    run_original(arguments);
  release_errors(&held);
  return end_like_replacement(status);
}
