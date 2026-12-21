// Member 6: killproc — terminate a process safely.
// Usage: killproc        (asks for the PID)
//        killproc <pid>

#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "user/killproc.h"

static int
terminate(const char *pidstr)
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

  // 5. Request termination
  r= kp_check_target(pid, &info);
 if(r!=KP_OK){
	printf("Termination cancelled: %s.\n",kp_message(r));
	return -1;
}
if((r=kp_request_kill(pid)) != KP_OK){
printf("Failed: %s.\n",kp_message(r));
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

int
main(int argc, char *argv[])
{
  char buf[32];

  if(argc > 2){
    printf("Usage: killproc [pid]\n");
    exit(1);
  }
  if(argc == 2)
    exit(terminate(argv[1]) == 0 ? 0 : 1);

  printf("Enter PID to terminate: ");
  gets(buf, sizeof(buf));
  exit(terminate(buf) == 0 ? 0 : 1);
}
