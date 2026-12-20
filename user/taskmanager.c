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

void
print_procs(void)
{
  struct procinfo procs[MAX_PROCS];
  int n = getprocs(procs, MAX_PROCS);

  if(n < 0){
    printf("taskmanager: getprocs failed\n");
    return;
  }

  printf("\nPID   PPID  STATE     SIZE       NAME\n");
  printf("----------------------------------------\n");
  for(int i = 0; i < n; i++){
    printf("%d     %d     %s  %lu     %s\n",
           procs[i].pid,
           procs[i].ppid,
           state_name(procs[i].state),
           procs[i].sz,
           procs[i].name);
  }
  printf("----------------------------------------\n");
  printf("Total processes: %d\n", n);
}

int
main(void)
{
  char buf[16];

  while(1){
    print_procs();

    printf("\nMenu:\n");
    printf("1. Refresh process list\n");
    printf("2. Exit\n");
    printf("Choose an option: ");

    gets(buf, sizeof(buf));
    int choice = atoi(buf);

    if(choice == 1){
      continue;
    } else if(choice == 2){
      printf("Exiting taskmanager...\n");
      break;
    } else {
      printf("Invalid choice, try again.\n");
    }
  }

  exit(0);
}
