// Member 6: killproc — terminate a process safely.
// Usage: killproc        (asks for the PID)
//        killproc <pid>
//
// The termination logic is kp_terminate() in killproc.h, shared with
// taskmanager's "Kill process" option.

#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "user/killproc.h"

int
main(int argc, char *argv[])
{
  char buf[32];

  if(argc > 2){
    printf("Usage: killproc [pid]\n");
    exit(1);
  }
  if(argc == 2)
    exit(kp_terminate(argv[1]) == 0 ? 0 : 1);

  printf("Enter PID to terminate: ");
  gets(buf, sizeof(buf));
  exit(kp_terminate(buf) == 0 ? 0 : 1);
}
