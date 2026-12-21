// Member 6: Process termination and safety — shared logic.
// Used by killproc.c (the command) and killtest.c (the tests).
// Include after "kernel/types.h" and "user/user.h".
//
// Depends on: getprocs() + struct procinfo (Members 1/2), kill() (xv6).
// No other member's file is modified.

#ifndef KILLPROC_H
#define KILLPROC_H

#include "kernel/param.h"     // NPROC
#include "kernel/riscv.h"     // needed by proc.h
#include "kernel/spinlock.h"  // needed by proc.h
#include "kernel/proc.h"      // enum procstate: the kernel's own state values
#include "kernel/procinfo.h"

// The kernel process table never holds more than NPROC entries.
#define KP_MAX_PROCS NPROC

// Largest value an int PID can hold.
#define KP_PID_MAX 2147483647

// Not every program uses every helper; avoid -Werror=unused-function.
#define KP_FN static __attribute__((unused))

// Result codes.
#define KP_OK           0
#define KP_BAD_FORMAT   1   // empty or not made only of digits
#define KP_NOT_POSITIVE 2   // 0
#define KP_TOO_LARGE    3   // does not fit in an int
#define KP_LIST_FAILED  4   // getprocs() failed
#define KP_NOT_FOUND    5   // no such process
#define KP_PROTECTED    6   // essential process
#define KP_ZOMBIE       7   // already exited
#define KP_KILL_FAILED  8   // kill() returned -1

// Outcome of kp_wait_exit().
#define KP_GONE     0       // removed from the table (parent already waited)
#define KP_EXITED   1       // ZOMBIE: exited, waiting for parent's wait()
#define KP_ALIVE    2       // still running after the timeout

KP_FN const char*
kp_state_name(int s)
{
  switch(s){
  case UNUSED:   return "UNUSED";
  case USED:     return "USED";
  case SLEEPING: return "SLEEPING";
  case RUNNABLE: return "RUNNABLE";
  case RUNNING:  return "RUNNING";
  case ZOMBIE:   return "ZOMBIE";
  default:       return "UNKNOWN";
  }
}

// Converts s to a PID without overflow. Accepts digits only;
// a trailing '\n' or '\r' (left by gets) is ignored.
KP_FN int
kp_parse_pid(const char *s, int *pid)
{
  int i = 0, v = 0, d;

  if(s == 0 || s[0] == 0 || s[0] == '\n' || s[0] == '\r')
    return KP_BAD_FORMAT;

  for(; s[i] && s[i] != '\n' && s[i] != '\r'; i++){
    if(s[i] < '0' || s[i] > '9')
      return KP_BAD_FORMAT;
    d = s[i] - '0';
    // v*10 + d must stay <= KP_PID_MAX. Checked before multiplying.
    if(v > (KP_PID_MAX - d) / 10){
      // keep scanning so "999999999999x" is still reported as bad format
      for(i++; s[i] && s[i] != '\n' && s[i] != '\r'; i++)
        if(s[i] < '0' || s[i] > '9')
          return KP_BAD_FORMAT;
      return KP_TOO_LARGE;
    }
    v = v * 10 + d;
  }
  if(v == 0)
    return KP_NOT_POSITIVE;
  *pid = v;
  return KP_OK;
}

// Finds pid using getprocs(). KP_OK and fills *out, or KP_NOT_FOUND / KP_LIST_FAILED.
KP_FN int
kp_find(int pid, struct procinfo *out)
{
  // static, not on the stack: 64 records = 2560 bytes, and the
  // xv6 user stack is small (overflowing it corrupts memory).
  static struct procinfo procs[KP_MAX_PROCS];
  int n = getprocs(procs, KP_MAX_PROCS);

  if(n < 0)
    return KP_LIST_FAILED;
  for(int i = 0; i < n; i++){
    if(procs[i].pid == pid){
      *out = procs[i];
      return KP_OK;
    }
  }
  return KP_NOT_FOUND;
}

// Reason pid must not be killed, or 0 if allowed.
KP_FN const char*
kp_protected_reason(struct procinfo *p)
{
  if(p->pid == 1 || strcmp(p->name, "init") == 0)
    return "init is the first process and must keep running";
  if(strcmp(p->name, "sh") == 0)
    return "the shell is an essential process";
  if(p->pid == getpid())
    return "a process cannot terminate itself with this tool";
  return 0;
}

// All checks before asking for confirmation.
KP_FN int
kp_check_target(int pid, struct procinfo *info)
{
  int r = kp_find(pid, info);
  if(r != KP_OK)
    return r;
  if(kp_protected_reason(info) != 0)
    return KP_PROTECTED;
  if(info->state == ZOMBIE)
    return KP_ZOMBIE;
  return KP_OK;
}

KP_FN int
kp_request_kill(int pid)
{
  return kill(pid) < 0 ? KP_KILL_FAILED : KP_OK;
}

// kill() only sets p->killed; the process exits the next time it
// returns to user space. Poll the table for up to max_ticks.
KP_FN int
kp_wait_exit(int pid, int max_ticks)
{
  struct procinfo info;
  for(int t = 0; t <= max_ticks; t++){
    int r = kp_find(pid, &info);
    if(r == KP_NOT_FOUND)
      return KP_GONE;
    if(r == KP_OK && info.state == ZOMBIE)
      return KP_EXITED;
    pause(1);
  }
  return KP_ALIVE;
}

KP_FN const char*
kp_message(int code)
{
  switch(code){
  case KP_OK:           return "ok";
  case KP_BAD_FORMAT:   return "PID must contain digits only";
  case KP_NOT_POSITIVE: return "PID must be greater than 0";
  case KP_TOO_LARGE:    return "PID is too large";
  case KP_LIST_FAILED:  return "could not read the process list (getprocs failed)";
  case KP_NOT_FOUND:    return "no process with that PID";
  case KP_PROTECTED:    return "this is a protected process";
  case KP_ZOMBIE:       return "process already exited (zombie waiting for its parent)";
  case KP_KILL_FAILED:  return "kill() failed (process may have just exited)";
  default:              return "unknown error";
  }
}

// The whole termination flow: validate, check, confirm, kill, report.
// Shared by killproc (the command) and taskmanager (menu option).
// Moved here from killproc.c by Member 7 during integration; unchanged.
KP_FN int
kp_terminate(const char *pidstr)
{
  char buf[16];
  struct procinfo info;
  const char *reason;
  int pid, r;

  // 1. PID format (digits only, > 0, fits in an int)
  if((r = kp_parse_pid(pidstr, &pid)) != KP_OK){
    printf("Error: %s.\n", kp_message(r));
    return -1;
  }

  // 2-3. Exists? protected? zombie?
  r = kp_check_target(pid, &info);
  if(r == KP_PROTECTED){
    reason = kp_protected_reason(&info);
    printf("Refused: %s (PID %d).\n", reason, pid);
    return -1;
  }
  if(r == KP_ZOMBIE){
    printf("PID %d (%s): %s.\n", pid, info.name, kp_message(r));
    return -1;
  }
  if(r != KP_OK){
    printf("Error: PID %d: %s.\n", pid, kp_message(r));
    return -1;
  }

  // 4. Confirmation
  printf("Terminate PID %d (%s, %s)? [y/n]: ",
         pid, info.name, kp_state_name(info.state));
  if(gets(buf, sizeof(buf))[0] == 0)
    buf[0] = 0;
  if(buf[0] != 'y' && buf[0] != 'Y'){
    printf("Cancelled.\n");
    return -1;
  }

  // 5. Request termination (re-check: the process may have changed)
  r = kp_check_target(pid, &info);
  if(r != KP_OK){
    printf("Termination cancelled: %s.\n", kp_message(r));
    return -1;
  }
  if((r = kp_request_kill(pid)) != KP_OK){
    printf("Failed: %s.\n", kp_message(r));
    return -1;
  }

  // 6. Report the result
  switch(kp_wait_exit(pid, 20)){
  case KP_GONE:
    printf("Success: PID %d terminated and removed.\n", pid);
    break;
  case KP_EXITED:
    printf("Success: PID %d terminated (zombie until its parent calls wait).\n", pid);
    break;
  default:
    printf("Kill requested for PID %d; it will exit when it next runs.\n", pid);
  }
  return 0;
}

#endif
