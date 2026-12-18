#ifndef PROCINFO_H
#define PROCINFO_H

struct procinfo{
int pid;
int ppid;
int state;
uint64 sz;
char name[16];
};

// Summary of all processes, filled by collect_stats().
struct procstats{
int total;      // all non-UNUSED processes
int used;
int sleeping;
int runnable;
int running;
int zombie;
uint64 totalsz; // sum of user memory sizes, bytes
};

#endif
