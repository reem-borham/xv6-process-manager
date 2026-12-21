# Testing and Integration (Member 7)

This document describes how the team's components fit together and how the
finished Process Viewer / Terminator is tested.

## 1. How the pieces connect

```
taskmanager (Members 4, 5, 6, 7)          killproc / killtest (Member 6)
        |  menu: list, search, filter, sort, kill, statistics
        v
getprocs(buf, max) / getprocstats(&st)    (Member 2: kernel/sysproc.c)
        v
collect_procs() / collect_stats()         (Members 1, 3: kernel/proc.c)
        v
struct proc table, read under wait_lock and p->lock
```

Integration changes made by Member 7:

| File | Change |
|------|--------|
| `user/taskmanager.c` | Added menu option 7 (kill a process) and 8 (show statistics); Exit is now 9. The process buffer is `static` so it no longer takes 2.5 KB of the one-page user stack. |
| `user/killproc.h`, `user/killproc.c` | Member 6's termination flow moved, unchanged, into `kp_terminate()` so `killproc` and `taskmanager` share one implementation. |
| `kernel/proc.c` | Bug fix in `kkill()`: reject PID <= 0 (see section 5). |
| `user/proctest.c`, `Makefile` | New test program (section 2). |
| `test_xv6.py` | Runs `proctest auto` and tests the new kill and statistics menu options. |
| `.github/workflows/main.yml` | Tests now run on every push and on every pull request into `main`, not only on `testing-integration`. |

## 2. Test program: `proctest`

| Command | Creates | State seen in taskmanager |
|---------|---------|---------------------------|
| `proctest sleep [n] [secs] &` | n children blocked reading a pipe | SLEEPING |
| `proctest cpu [n] [secs] &` | n children in an endless loop | RUNNING / RUNNABLE |
| `proctest zombie [n] [secs] &` | n children that exit at once | ZOMBIE |
| `proctest mix [secs] &` | one of each | all three |
| `proctest auto` | automated tests (section 3) | n/a |

The demo modes keep their children for `secs` seconds (default 60), without
calling `wait()`, then kill and reap them. A child killed from taskmanager
meanwhile is shown as ZOMBIE until then, which demonstrates that termination
is a request, and that a dead process stays in the table until its parent
calls `wait()`.

Sleeping children block on a pipe instead of calling `pause()`, because a
process in `pause()` is woken on every clock tick and is often seen as RUNNABLE.

## 3. Automated tests (`proctest auto`)

| # | Area | Checks |
|---|------|--------|
| 1 | Invalid PIDs | `kill(-1)`, `kill(0)` and `kill(99999)` return -1; a process created after `kill(0)` runs normally |
| 2 | System call arguments | `getprocs` rejects a null buffer, max <= 0 and an unmapped address; `max = 1` returns 1 record; `getprocstats(null)` fails; stats total equals getprocs count |
| 3 | Sleeping process | listed as SLEEPING with the right ppid and non-zero size; kill returns 0; becomes ZOMBIE; reaped with status -1; then no longer listed |
| 4 | CPU-intensive process | listed as RUNNING/RUNNABLE; kill stops it at the next timer interrupt; reaped with status -1 |
| 5 | Zombie process | listed as ZOMBIE; `wait()` returns its own status (7); removed from the list; later `kill()` returns -1 |
| 6 | Orphan | after its parent exits, ppid becomes 1 (init); it can be killed; init reaps it |
| 7 | Concurrent activity | 12 mixed children all listed with our ppid, all killed, all reaped, none left |
| 8 | Full process table | `fork()` fails cleanly at NPROC; `getprocs`/`getprocstats` report exactly NPROC processes; all cleaned up |

## 4. End-to-end tests (`test_xv6.py`, run by GitHub Actions)

GitHub builds xv6, boots it in QEMU and types into its console:

1. `procstat` self-checks (Member 3)
2. `killtest` self-checks (Member 6)
3. `killproc abc` is rejected, `killproc 1` is refused
4. `proctest auto` (Member 7)
5. taskmanager: refresh, search by PID and name, filter by state, sort by PID and
   size, invalid choices, exit (Members 4, 5)
6. taskmanager with a background `proctest sleep` process (Member 7): the sleeper is
   listed as SLEEPING; statistics are shown; the kill option refuses init, rejects
   `abc` and a missing PID, can be cancelled, and kills the sleeper, which then shows
   as ZOMBIE

The full console log is attached to each run as `xv6-test-results`.

**Running it:** push a branch to GitHub and open the **Actions** tab, or run
`python3 test_xv6.py` on Ubuntu after installing the packages listed in
`.github/workflows/main.yml`.

## 5. Bug found: `kill(0)` killed the next new process

Unused process-table slots have `pid == 0`. `kkill()` searched the table for a
matching PID, so `kill(0)` matched the first unused slot and set its `killed`
flag. `allocproc()` does not clear `killed`, so the next process created in that
slot died as soon as it started. Running `kill 0` in the shell was enough to
trigger it. The fix is to reject `pid <= 0` at the top of `kkill()`, and proctest
test 1 checks it.

## 6. Results

| Run | Date | Result |
|-----|------|--------|
| GitHub Actions | | |
