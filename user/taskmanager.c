#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/procinfo.h"
#include "user/user.h"
#include "user/killproc.h"   // Member 6: safe termination (kp_terminate)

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

void print_procs(void)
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
void print_processes(struct procinfo *procs, int n)
{
    printf("\nPID   PPID   STATE   SIZE   NAME\n");

    for(int i = 0; i < n; i++){
        printf("%d    %d    %s    %lu    %s\n",
            procs[i].pid,
            procs[i].ppid,
            state_name(procs[i].state),
            procs[i].sz,
            procs[i].name);
    }
}


// Search process by PID
void search_by_pid(struct procinfo *procs, int n, int pid)
{
    int found = 0;

    for(int i = 0; i < n; i++){
        if(procs[i].pid == pid){
            printf("\nProcess found:\n");
            print_processes(&procs[i], 1);
            found = 1;
            break;
        }
    }
    if(!found)
        printf("Process with PID %d not found.\n", pid);
}

// Sort processes by PID 
void sort_by_pid(struct procinfo *procs, int n)
{
    int i, j;
    struct procinfo temp;

    for(i = 0; i < n - 1; i++){
        for(j = 0; j < n - i - 1; j++){
            if(procs[j].pid > procs[j+1].pid){
                temp = procs[j];
                procs[j] = procs[j+1];
                procs[j+1] = temp;
            }
        }
    }
}
// Search process by name

void search_by_name(struct procinfo *procs, int n, char *name)

{

    int found = 0;
 
    for(int i = 0; i < n; i++){

        if(strcmp(procs[i].name, name) == 0){

            print_processes(&procs[i], 1);

            found++;

        }

    }
 
    if(found == 0)

        printf("No processes found with that name.\n");

    else

        printf("Matching processes: %d\n", found);

}

// Filter processes by state
void filter_by_state(struct procinfo *procs, int n, int state)

{

    int found = 0;
 
    for(int i = 0; i < n; i++){

        if(procs[i].state ==  state){

            print_processes(&procs[i], 1);

            found++;

        }

    }
 
    if(found == 0)

        printf("No processes found with that state.\n");

    else

        printf("Matching processes: %d\n", found);

}


// Sort processes by address-space size (ascending)
void sort_by_size(struct procinfo *procs, int n)
{
    struct procinfo temp;

    for(int i = 0; i < n - 1; i++){
        for(int j = 0; j < n - i - 1; j++){
            if(procs[j].sz > procs[j+1].sz){
                temp = procs[j];
                procs[j] = procs[j+1];
                procs[j+1] = temp;
            }
        }
    }
}




// Member 3's summary statistics, shown from the menu.
void print_stats(void)
{
    struct procstats st;

    if(getprocstats(&st) < 0){
        printf("Error getting statistics\n");
        return;
    }
    printf("\nTotal: %d | Running: %d | Runnable: %d | Sleeping: %d | Zombie: %d | Used: %d\n",
           st.total, st.running, st.runnable, st.sleeping, st.zombie, st.used);
    printf("Total memory: %lu bytes\n", st.totalsz);
}

int main(void)
{
    char buf[16];
    // static, not on the stack: 64 records = 2560 bytes and the xv6 user
    // stack is a single 4096-byte page.
    static struct procinfo procs[MAX_PROCS];
    int n, choice;

    while(1){

        n = getprocs(procs, MAX_PROCS);

        if(n < 0){
            printf("Error getting processes\n");
            exit(1);
        }

        printf("\n========== TASK MANAGER ==========\n");
        printf("1. Refresh process list\n");
        printf("2. Search by PID\n");
        printf("3. Search by process name\n");
        printf("4. Filter by process state\n");
        printf("5. Sort by PID\n");
        printf("6. Sort by Size\n");
        printf("7. Kill process\n");
        printf("8. Show statistics\n");
        printf("9. Exit\n");

        printf("Choose an option: ");
        gets(buf, sizeof(buf));

        choice = atoi(buf);

        if(choice == 1){
            print_processes(procs, n);
        }
        else if(choice == 2){
            int pid;

            printf("Enter PID: ");
            gets(buf, sizeof(buf));
            pid= atoi(buf);

            search_by_pid(procs, n, pid);
        }
        else if(choice == 3){
            printf("Enter process name: ");
            gets(buf, sizeof(buf));
		
	 for(int i = 0; buf[i] != '\0'; i++){
   		 if(buf[i] == '\n' || buf[i] == '\r'){
       			 buf[i] = '\0';
       			 break;
   		 }
	}

            search_by_name(procs, n, buf);
        }
        else if(choice == 4){
            int state;

            printf("Select state:\n");
            printf("1. USED\n");
            printf("2. SLEEPING\n");
            printf("3. RUNNABLE\n");
            printf("4. RUNNING\n");
            printf("5. ZOMBIE\n");

            gets(buf, sizeof(buf));
            state = atoi(buf);

            if(state >= 1 && state <= 5){
                filter_by_state(procs, n, state);
            }
            else{
                printf("Invalid state!\n");
            }
        }
        else if(choice == 5){
            sort_by_pid(procs, n);
            print_processes(procs, n);
        }
        else if(choice == 6){
            sort_by_size(procs, n);
            print_processes(procs, n);
        }
        else if(choice == 7){
            printf("Enter PID to terminate: ");
            gets(buf, sizeof(buf));
            kp_terminate(buf);
        }
        else if(choice == 8){
            print_stats();
        }
        else if(choice == 9){
            printf("Exiting taskmanager...\n");
            break;
        }
        else{
            printf("Invalid choice, try again.\n");
        }
    }

    exit(0);
}
