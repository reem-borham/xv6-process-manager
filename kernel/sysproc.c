#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "vm.h"
#include "procinfo.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return kfork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return kwait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int t;
  int n;

  argint(0, &n);
  argint(1, &t);
  addr = myproc()->sz;

  if(t == SBRK_EAGER || n < 0) {
    if(growproc(n) < 0) {
      return -1;
    }
  } else {
    // Lazily allocate memory for this process: increase its memory
    // size but don't allocate memory. If the processes uses the
    // memory, vmfault() will allocate it.
    if(addr + n < addr)
      return -1;
   struct proc *p=myproc();
  acquire(&p->lock);
  p->sz+=n;
release(&p->lock);
  }
  return addr;
}

uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kkill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

uint64
sys_getprocs(void)
{
  uint64 uaddr;
  int max, cap, n;
  struct procinfo *kbuf;

  argaddr(0, &uaddr);
  argint(1, &max);

  if(uaddr == 0 || max <= 0)
    return -1;

  cap = PGSIZE / sizeof(struct procinfo);

  if(cap <= 0)
    return -1;
  if(max > cap)
    max = cap;

  kbuf = kalloc();
  if(kbuf == 0)
    return -1;

  n = collect_procs(kbuf, max);
  
  if(n < 0 || copyout(myproc()->pagetable, uaddr, (char*)kbuf, n * sizeof(struct procinfo)) < 0)
    n = -1;

  kfree((char*)kbuf);
  return n;
}

uint64
sys_getprocstats(void)
{
  uint64 uaddr;
  struct procstats st;

  argaddr(0, &uaddr);
  if(uaddr == 0)
    return -1;

  // Gather under the process locks, copy to user space with no locks held.
  if(collect_stats(&st) < 0)
    return -1;
  if(copyout(myproc()->pagetable, uaddr, (char*)&st, sizeof(st)) < 0)
    return -1;
  return st.total;
}
