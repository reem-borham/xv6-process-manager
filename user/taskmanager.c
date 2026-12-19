#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/procinfo.h"
#include "user/user.h"

#define MAX_PROCS 64

static const char*
state_name(int s)
{
  switch(s){
  case 0: return "UNUSED";
  case 1: return "USED";
  case 2: return "SLEEPING";
  case 3: return "RUNNABLE";
  case 4: return "RUNNING";
  case 5: return "ZOMBIE";
  default: return "UNKNOWN";
  }
}

int
main(void)
{
  struct procinfo procs[MAX_PROCS];
  int n = getprocs(procs, MAX_PROCS);

  if(n < 0){
    printf("taskmanager: getprocs failed\n");
    exit(1);
  }

  printf("PID   PPID  STATE     SIZE       NAME\n");
  for(int i = 0; i < n; i++){
    printf("%d     %d     %s  %l     %s\n",
           procs[i].pid,
           procs[i].ppid,
           state_name(procs[i].state),
           procs[i].sz,
           procs[i].name);
  }

  exit(0);
}
