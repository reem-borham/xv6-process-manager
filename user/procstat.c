// procstat: print detailed process records (getprocs) and summary
// statistics (getprocstats), then self-check them.

#include "kernel/types.h"
#include "kernel/procinfo.h"
#include "user/user.h"

#define MAXP 64

static char *statename[] = {
  "unused", "used", "sleep", "runble", "run", "zombie"
};

static int failures;

static void
check(int ok, char *what)
{
  printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
  if(!ok)
    failures++;
}

static struct procinfo*
find(struct procinfo *list, int n, int pid)
{
  for(int i = 0; i < n; i++)
    if(list[i].pid == pid)
      return &list[i];
  return 0;
}

static int
snapshot(struct procinfo *list, struct procstats *st)
{
  int n = getprocs(list, MAXP);
  if(n < 0 || getprocstats(st) < 0){
    printf("procstat: syscall failed\n");
    exit(1);
  }
  return n;
}

static void
show(struct procinfo *list, int n, struct procstats *st)
{
  printf("PID  PPID STATE  SIZE     NAME\n");
  for(int i = 0; i < n; i++)
    printf("%d    %d    %s  %lu  %s\n", list[i].pid, list[i].ppid,
           statename[list[i].state], list[i].sz, list[i].name);
  printf("Total: %d | Running: %d | Runnable: %d | Sleeping: %d | Zombie: %d | Mem: %lu bytes\n",
         st->total, st->running, st->runnable, st->sleeping, st->zombie,st->totalsz);
}

int
main(void)
{
  static struct procinfo list[MAXP];
  struct procstats st;
  struct procinfo *me;
  int n, me_pid = getpid();

  // This xv6 build does not zero fresh user pages (LAB_SYSCALL), so never
  // rely on .bss being zero.
  failures = 0;

  // Spawn one sleeping child (blocked reading an empty pipe) and one
  // zombie child (parent does not wait yet).
  int fds[2];
  if(pipe(fds) < 0){
    printf("procstat: pipe failed\n");
    exit(1);
  }
  int sleeper = fork();
  if(sleeper == 0){
    char c;
    close(fds[1]);
    read(fds[0], &c, 1);   // blocks until the parent closes the write end
    exit(0);
  }
  close(fds[0]);
  int zomb = fork();
  if(zomb == 0)
    exit(0);
  pause(5);  // let the zombie child exit

  n = snapshot(list, &st);
  show(list, n, &st);

  printf("Checks:\n");
  me = find(list, n, me_pid);
  check(me != 0, "own process is listed");
  if(me){
    check(me->ppid > 0, "own ppid is a real pid");
    check(me->sz > 0, "own size is non-zero");
  }
  struct procinfo *s = find(list, n, sleeper);
  check(s && s->ppid == me_pid, "sleeping child has ppid == my pid");
  check(s && s->state == 2, "sleeping child is in SLEEPING state");
  struct procinfo *z = find(list, n, zomb);
  check(z && z->ppid == me_pid, "zombie child has ppid == my pid");
  check(z && z->state == 5, "zombie child is in ZOMBIE state");
  check(st.zombie >= 1, "stats count at least one zombie");
  check(st.used + st.sleeping + st.runnable + st.running + st.zombie == st.total,
        "per-state counts add up to total");
  check(st.running >= 1, "stats count at least one running process");

  // Memory growth must show up in sz.
  uint64 before = me ? me->sz : 0;
  if(sbrk(3 * 4096) == SBRK_ERROR){
	printf("procstat: sbrk failed\n");
	exit(1);
}
  n = snapshot(list, &st);
  me = find(list, n, me_pid);
  check(me && me->sz == before + 3 * 4096, "sz grows after sbrk");

  close(fds[1]);         // wakes the sleeping child so it can exit
  wait(0);
  wait(0);
  n = snapshot(list, &st);
  check(find(list, n, zomb) == 0, "zombie reaped after wait()");

  if(failures){
    printf("procstat: %d check(s) FAILED\n", failures);
    exit(1);
  }
  printf("procstat: all checks passed\n");
  exit(0);
}
