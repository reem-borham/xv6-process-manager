// Member 6: automated tests for process termination.
// Checks PID validation, protection, state compatibility with the
// kernel, and real integration with getprocs() and kill().

#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "user/killproc.h"

// In this lab build (LAB_SYSCALL) the kernel does not zero new user
// pages, so globals start with junk: they are reset in main().
static int passed, failed;

static void
check(int ok, const char *name)
{
  if(ok){
    passed++;
    printf("  PASS  %s\n", name);
  } else {
    failed++;
    printf("  FAIL  %s\n", name);
  }
}

static int
parse_is(const char *s, int want)
{
  int pid = -1;
  return kp_parse_pid(s, &pid) == want;
}

static void
test_parse(void)
{
  int pid = 0;
  printf("[1] PID validation\n");
  check(parse_is("", KP_BAD_FORMAT),            "empty input rejected");
  check(parse_is("\n", KP_BAD_FORMAT),          "newline only rejected");
  check(parse_is("abc", KP_BAD_FORMAT),         "letters rejected");
  check(parse_is("12a", KP_BAD_FORMAT),         "mixed digits/letters rejected");
  check(parse_is("-5", KP_BAD_FORMAT),          "negative rejected");
  check(parse_is(" 5", KP_BAD_FORMAT),          "leading space rejected");
  check(parse_is("0", KP_NOT_POSITIVE),         "0 rejected");
  check(parse_is("000", KP_NOT_POSITIVE),       "000 rejected");
  check(parse_is("2147483648", KP_TOO_LARGE),   "INT_MAX+1 rejected (no overflow)");
  check(parse_is("99999999999", KP_TOO_LARGE),  "11 digits rejected");
  check(parse_is("4294967297", KP_TOO_LARGE),   "2^32+1 rejected (would wrap to 1)");
  check(parse_is("99999999999x", KP_BAD_FORMAT),"long + letter is bad format");
  check(kp_parse_pid("2147483647", &pid) == KP_OK && pid == 2147483647, "INT_MAX accepted");
  check(kp_parse_pid("007\n", &pid) == KP_OK && pid == 7, "\"007\\n\" parses to 7");
}

static void
test_lookup_and_protection(void)
{
  struct procinfo info;
  int maxpid = 0, n;
  static struct procinfo procs[KP_MAX_PROCS];

  printf("[2] getprocs() integration and protection\n");
  n = getprocs(procs, KP_MAX_PROCS);
  check(n > 0, "getprocs returns at least one process");
  for(int i = 0; i < n; i++)
    if(procs[i].pid > maxpid)
      maxpid = procs[i].pid;

  check(kp_find(getpid(), &info) == KP_OK && info.pid == getpid(),
        "own PID found through getprocs");
  check(kp_check_target(maxpid + 1000, &info) == KP_NOT_FOUND, "nonexistent PID reported");
  check(kp_check_target(1, &info) == KP_PROTECTED, "init (PID 1) protected");
  check(kp_check_target(getpid(), &info) == KP_PROTECTED, "self protected");

  int sh = -1;
  for(int i = 0; i < n; i++)
    if(strcmp(procs[i].name, "sh") == 0)
      sh = procs[i].pid;
  if(sh > 0)
    check(kp_check_target(sh, &info) == KP_PROTECTED, "shell protected");
  else
    printf("  SKIP  shell protected (no sh process found)\n");
}

static void
test_states(void)
{
  struct procinfo info;
  int pid, st;

  printf("[3] State values match the kernel\n");

  // SLEEPING: child blocked reading an empty pipe. (A child in pause()
  // is woken on every clock tick, so it is often seen as RUNNABLE.)
  int fds[2];
  char c;
  pipe(fds);
  pid = fork();
  if(pid == 0){ close(fds[1]); read(fds[0], &c, 1); exit(0); }
  close(fds[0]);
  pause(3);
  check(kp_find(pid, &info) == KP_OK && info.state == SLEEPING,
        "child blocked on a pipe reported as SLEEPING");
  close(fds[1]);            // read() returns 0, child exits normally
  check(wait(&st) == pid && st == 0, "blocked child exits after pipe closes");

  // ZOMBIE: child exited, parent has not called wait() yet
  pid = fork();
  if(pid == 0) exit(0);
  pause(3);
  check(kp_find(pid, &info) == KP_OK && info.state == ZOMBIE,
        "exited child reported as ZOMBIE");
  check(kp_check_target(pid, &info) == KP_ZOMBIE, "zombie is not killed again");
  check(wait(&st) == pid && st == 0, "zombie reaped by wait()");
  check(kp_find(pid, &info) == KP_NOT_FOUND, "reaped child no longer listed");
}

static void
test_kill(void)
{
  int pid, st;
  struct procinfo info;

  printf("[4] kill() integration\n");

  // Sleeping target
  pid = fork();
  if(pid == 0){ for(;;) pause(1000); }
  pause(2);
  check(kp_check_target(pid, &info) == KP_OK, "sleeping child is a valid target");
  check(kp_request_kill(pid) == KP_OK, "kill(sleeping child) returns 0");
  check(kp_wait_exit(pid, 50) == KP_EXITED, "sleeping child exits (ZOMBIE)");
  check(wait(&st) == pid && st == -1, "wait() returns it with status -1");
  check(kp_request_kill(pid) == KP_KILL_FAILED, "kill() on reaped PID fails");

  // CPU-bound target: only stops at a timer interrupt
  pid = fork();
  if(pid == 0){ volatile int x = 0; for(;;) x++; }
  pause(2);
  check(kp_request_kill(pid) == KP_OK, "kill(CPU-bound child) returns 0");
  check(kp_wait_exit(pid, 50) == KP_EXITED, "CPU-bound child exits");
  check(wait(&st) == pid && st == -1, "CPU-bound child reaped with status -1");
}

#define NCHILD 5

static void
test_concurrent(void)
{
  int pids[NCHILD], st, reaped = 0, ok = 1;

  printf("[5] Concurrent termination\n");
  for(int i = 0; i < NCHILD; i++){
    pids[i] = fork();
    if(pids[i] == 0){
      if(i % 2){ volatile int x = 0; for(;;) x++; }
      for(;;) pause(1000);
    }
  }
  pause(2);
  for(int i = 0; i < NCHILD; i++)
    if(kp_request_kill(pids[i]) != KP_OK)
      ok = 0;
  check(ok, "kill() accepted for all children");
  for(int i = 0; i < NCHILD; i++)
    if(wait(&st) > 0 && st == -1)
      reaped++;
  check(reaped == NCHILD, "all children terminated and reaped");
  check(wait(&st) == -1, "no children left");
}

int
main(void)
{
  passed = 0;
  failed = 0;
  printf("killtest: Member 6 termination tests\n");
  test_parse();
  test_lookup_and_protection();
  test_states();
  test_kill();
  test_concurrent();
  printf("killtest: %d passed, %d failed\n", passed, failed);
  exit(failed ? 1 : 0);
}
