// Member 7: proctest -- test programs and integration tests.
//
// Creates processes in every lifecycle state (sleeping, CPU-bound, zombie,
// orphan) and checks that the kernel (fork/kill/wait/exit) and the team's
// getprocs()/getprocstats() system calls agree about them.
//
// Usage:
//   proctest auto                  automated tests, prints PASS/FAIL
//   proctest sleep  [n] [secs] &   n children blocked on a pipe   (SLEEPING)
//   proctest cpu    [n] [secs] &   n children in an endless loop  (RUNNING/RUNNABLE)
//   proctest zombie [n] [secs] &   n children that exit at once   (ZOMBIE)
//   proctest mix        [secs] &   one sleeper, one CPU hog, one zombie
//
// The demo modes keep their children for secs seconds (default 60) so they
// can be inspected or killed with taskmanager, then kill and reap them.

#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "user/killproc.h"   // Member 6 helpers, kernel state names, NPROC

#define SLEEPER 0
#define SPINNER 1
#define QUICK   2            // exits with status 7 -> ZOMBIE until waited for

#define MAXKIDS NPROC

// This lab build does not zero fresh user pages (LAB_SYSCALL), so these
// are set in main(), never relied on to start at 0.
static int passed, failed;
static int hold[2];          // SLEEPER children block reading hold[0]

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
spawn(int kind)
{
  int pid = fork();
  if(pid != 0)
    return pid;              // parent (or -1 if fork failed)

  if(kind == SLEEPER){
    char c;
    close(hold[1]);
    read(hold[0], &c, 1);    // blocks: the parent keeps the write end open
    exit(0);
  }
  if(kind == SPINNER){
    volatile int x = 0;
    for(;;)
      x++;
  }
  exit(7);
}

static const char*
kind_name(int kind)
{
  if(kind == SLEEPER) return "sleeper";
  if(kind == SPINNER) return "cpu-hog";
  return "zombie";
}

// ------------------------------------------------------------- demo modes

static void
demo(int *kinds, int n, int secs)
{
  int pids[MAXKIDS];
  int count = 0;

  printf("proctest: parent pid %d\n", getpid());
  for(int i = 0; i < n; i++){
    pids[count] = spawn(kinds[i]);
    if(pids[count] < 0){
      printf("proctest: fork failed after %d children\n", count);
      break;
    }
    printf("proctest: started %s pid %d\n", kind_name(kinds[i]), pids[count]);
    count++;
  }
  printf("proctest: keeping them for %d s, run taskmanager now\n", secs);

  // No wait() here, so exited or killed children stay ZOMBIE meanwhile.
  pause(secs * 10);

  for(int i = 0; i < count; i++)
    kill(pids[i]);
  for(int i = 0; i < count; i++)
    wait(0);
  printf("proctest: demo done, %d children cleaned up\n", count);
}

// --------------------------------------------------------- automated tests

static struct procinfo table[NPROC];   // static: the user stack is one page

// Number of listed processes whose parent is ppid.
static int
count_children(int ppid)
{
  int n = getprocs(table, NPROC), c = 0;
  for(int i = 0; i < n; i++)
    if(table[i].ppid == ppid)
      c++;
  return c;
}

static void
test_invalid_pids(void)
{
  int pid, st = 0;

  printf("[1] kill() with invalid PIDs (kernel level)\n");
  check(kill(-1) == -1, "kill(-1) returns -1");
  check(kill(99999) == -1, "kill(99999) returns -1");
  // Unused process-table slots have pid 0. Before the fix in kkill(),
  // kill(0) marked an unused slot as killed and the next new process
  // died at once.
  check(kill(0) == -1, "kill(0) returns -1");
  pid = fork();
  if(pid == 0)
    exit(5);
  check(wait(&st) == pid && st == 5,
        "a process created after kill(0) runs normally (not born killed)");
}

static void
test_syscall_args(void)
{
  struct procstats st;
  int n;

  printf("[2] getprocs()/getprocstats() arguments\n");
  check(getprocs(0, 10) == -1, "getprocs(null buffer) returns -1");
  check(getprocs(table, 0) == -1, "getprocs(max = 0) returns -1");
  check(getprocs(table, -5) == -1, "getprocs(max < 0) returns -1");
  check(getprocs(table, 1) == 1, "getprocs(max = 1) returns exactly 1 record");
  check(getprocs((struct procinfo*)(1L << 37), 10) == -1,
        "getprocs(unmapped address) returns -1, no crash");
  check(getprocstats(0) == -1, "getprocstats(null) returns -1");
  n = getprocs(table, NPROC);
  check(getprocstats(&st) >= 0 && st.total == n,
        "getprocstats total equals getprocs count");
}

static void
test_sleeping(void)
{
  struct procinfo info;
  int pid, st = 0;

  memset(&info, 0, sizeof(info));

  printf("[3] Sleeping process\n");
  pid = spawn(SLEEPER);
  pause(3);
  check(kp_find(pid, &info) == KP_OK && info.state == SLEEPING,
        "child blocked on a pipe is listed as SLEEPING");
  check(info.ppid == getpid(), "its ppid is our pid");
  check(info.sz > 0, "its size is non-zero");
  check(kill(pid) == 0, "kill(sleeping child) returns 0");
  check(kp_wait_exit(pid, 50) == KP_EXITED, "it becomes ZOMBIE (we have not waited)");
  check(wait(&st) == pid && st == -1, "wait() reaps it with status -1");
  check(kp_find(pid, &info) == KP_NOT_FOUND, "it is no longer listed");
}

static void
test_cpu(void)
{
  struct procinfo info;
  int pid, st = 0;

  memset(&info, 0, sizeof(info));

  printf("[4] CPU-intensive process\n");
  pid = spawn(SPINNER);
  pause(3);
  check(kp_find(pid, &info) == KP_OK &&
        (info.state == RUNNING || info.state == RUNNABLE),
        "CPU hog is listed as RUNNING or RUNNABLE");
  check(kill(pid) == 0, "kill(CPU hog) returns 0");
  check(kp_wait_exit(pid, 50) == KP_EXITED, "it stops at the next timer interrupt");
  check(wait(&st) == pid && st == -1, "wait() reaps it with status -1");
}

static void
test_zombie(void)
{
  struct procinfo info;
  int pid, st = 0;

  memset(&info, 0, sizeof(info));

  printf("[5] Zombie process\n");
  pid = spawn(QUICK);
  pause(3);
  check(kp_find(pid, &info) == KP_OK && info.state == ZOMBIE,
        "exited child is listed as ZOMBIE");
  printf("  INFO  kernel kill(zombie) returned %d\n", kill(pid));
  check(wait(&st) == pid && st == 7, "wait() returns its own exit status (7)");
  check(kp_find(pid, &info) == KP_NOT_FOUND, "reaped zombie is no longer listed");
  check(kill(pid) == -1, "kill(reaped PID) returns -1");
}

static void
test_orphan(void)
{
  struct procinfo info;
  int p[2], child, gpid = -1;

  memset(&info, 0, sizeof(info));

  printf("[6] Orphan process (adopted by init)\n");
  pipe(p);
  child = fork();
  if(child == 0){
    int g = spawn(SLEEPER);
    write(p[1], &g, sizeof(g));
    exit(0);                 // the grandchild is now an orphan
  }
  read(p[0], &gpid, sizeof(gpid));
  close(p[0]);
  close(p[1]);
  wait(0);
  pause(2);
  check(gpid > 0 && kp_find(gpid, &info) == KP_OK, "grandchild is listed");
  check(info.ppid == 1, "its ppid changed to 1 (init)");
  check(kill(gpid) == 0, "kill() works on a process we are not the parent of");
  pause(10);
  check(kp_find(gpid, &info) == KP_NOT_FOUND, "init reaped it");
}

static void
test_concurrent(void)
{
  int pids[12], n = 0, reaped = 0, ok = 1;

  printf("[7] Concurrent activity (12 mixed children)\n");
  for(int i = 0; i < 12; i++){
    int pid = spawn(i % 3);  // SLEEPER, SPINNER, QUICK in turn
    if(pid < 0)
      break;
    pids[n++] = pid;
  }
  check(n == 12, "created 12 children");
  pause(5);
  check(count_children(getpid()) == n, "getprocs lists all of them with our ppid");
  for(int i = 0; i < n; i++)
    if(kill(pids[i]) != 0)
      ok = 0;
  check(ok, "kill() returned 0 for every child");
  while(wait(0) > 0)
    reaped++;
  check(reaped == n, "every child was reaped");
  check(count_children(getpid()) == 0, "none of them are listed any more");
}

static void
test_full_table(void)
{
  static int pids[MAXKIDS];
  struct procstats st;
  int n = 0, reaped = 0;

  printf("[8] Full process table (NPROC = %d)\n", NPROC);
  while(n < MAXKIDS){
    int pid = spawn(SLEEPER);
    if(pid < 0)
      break;
    pids[n++] = pid;
  }
  printf("  INFO  created %d children before fork() failed\n", n);
  check(n > 0 && n < MAXKIDS, "fork() fails cleanly when the table is full");
  check(getprocs(table, NPROC) == NPROC, "getprocs returns all NPROC records");
  check(getprocstats(&st) == NPROC, "getprocstats counts NPROC processes");
  for(int i = 0; i < n; i++)
    kill(pids[i]);
  while(wait(0) > 0)
    reaped++;
  check(reaped == n, "all children cleaned up");
}

static void __attribute__((noreturn))
autotest(void)
{
  printf("proctest: Member 7 integration tests (pid %d)\n", getpid());
  test_invalid_pids();
  test_syscall_args();
  test_sleeping();
  test_cpu();
  test_zombie();
  test_orphan();
  test_concurrent();
  test_full_table();
  printf("proctest: %d passed, %d failed\n", passed, failed);
  if(failed == 0)
    printf("proctest: ALL TESTS PASSED\n");
  exit(failed ? 1 : 0);
}

// -------------------------------------------------------------------- main

static void __attribute__((noreturn))
usage(void)
{
  printf("usage: proctest auto | sleep [n] [secs] | cpu [n] [secs]"
         " | zombie [n] [secs] | mix [secs]\n");
  exit(1);
}

int
main(int argc, char *argv[])
{
  int kinds[MAXKIDS], n, secs, kind;

  passed = 0;
  failed = 0;
  if(argc < 2)
    usage();
  if(pipe(hold) < 0){
    printf("proctest: pipe failed\n");
    exit(1);
  }

  if(strcmp(argv[1], "auto") == 0)
    autotest();

  if(strcmp(argv[1], "mix") == 0){
    secs = argc > 2 ? atoi(argv[2]) : 60;
    kinds[0] = SLEEPER;
    kinds[1] = SPINNER;
    kinds[2] = QUICK;
    demo(kinds, 3, secs > 0 ? secs : 60);
    exit(0);
  }

  if(strcmp(argv[1], "sleep") == 0)
    kind = SLEEPER;
  else if(strcmp(argv[1], "cpu") == 0)
    kind = SPINNER;
  else if(strcmp(argv[1], "zombie") == 0)
    kind = QUICK;
  else
    usage();

  n = argc > 2 ? atoi(argv[2]) : 3;
  secs = argc > 3 ? atoi(argv[3]) : 60;
  if(n < 1)
    n = 1;
  if(n > MAXKIDS)
    n = MAXKIDS;
  for(int i = 0; i < n; i++)
    kinds[i] = kind;
  demo(kinds, n, secs > 0 ? secs : 60);
  exit(0);
}
