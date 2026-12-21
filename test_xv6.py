#!/usr/bin/env python3
"""Run from the xv6 project root on Ubuntu. Requires python3-pexpect.
Uses the project's make qemu target, which regenerates fs.img.
Exit codes: 0 passed, 1 failed checks, 2 incomplete run.
"""
import re
import sys
import time
from pathlib import Path
import pexpect

MENU = 'Choose an option: '
SHELL = r'(?m)^\$ '
ROW = re.compile(r'(?m)^[ \t]*(\d+)\s+(\d+)\s+(\w+)\s+(\d+)\s+(\S+)[ \t]*\r*$')

def run(vm):
    results = []
    def check(label, ok):
        results.append(bool(ok))
        print('PASS' if ok else 'FAIL', label, flush=True)
    def send(value, prompt):
        vm.sendline(str(value))
        vm.expect(prompt, timeout=60)
        return vm.before
    def choose(number, prompt=None, value=None):
        if prompt:
            send(number, prompt)
            return send(value, MENU)
        return send(number, MENU)
    def rows(output):
        return [(int(a), int(b), c, int(d), e) for a,b,c,d,e in ROW.findall(output)]

    vm.expect(SHELL, timeout=180)
    check('procstat self-checks', 'procstat: all checks passed' in send('procstat', SHELL))
    output = send('killtest', SHELL)
    check('killtest self-checks', re.search(r'killtest: [1-9]\d* passed, 0 failed', output))
    check('reject invalid PID', 'Error:' in send('killproc abc', SHELL))
    check('protect init', 'Refused:' in send('killproc 1', SHELL))
    output = send('proctest auto', SHELL)
    check('proctest integration tests', 'proctest: ALL TESTS PASSED' in output)
    for line in re.findall(r'(?m)^\s*FAIL .*$', output):
        print('   ', line.strip(), flush=True)
    send('taskmanager', MENU)
    base = rows(choose(1))
    check('refresh lists expected programs', {'init','sh','taskmanager'} <= {p[4] for p in base})
    def ids(items):
        return sorted(p[0] for p in items)
    check('search PID 1', [(p[0],p[4]) for p in rows(choose(2,'Enter PID: ',1))] == [(1,'init')])
    check('missing PID', 'not found' in choose(2,'Enter PID: ',999999))
    matches = rows(choose(3,'Enter process name: ','sh'))
    check('search name sh', matches and all(p[4]=='sh' for p in matches)
          and ids(matches)==ids([p for p in base if p[4]=='sh']))
    check('missing name', 'No processes found' in choose(3,'Enter process name: ','no_such_proc'))
    sleeping = rows(choose(4,'5. ZOMBIE',2))
    check('filter sleeping', sleeping and all(p[2]=='SLEEPING' for p in sleeping))
    check('invalid state', 'Invalid state' in choose(4,'5. ZOMBIE',9))
    for option, field, name in [(5,0,'PID'),(6,3,'size')]:
        data = rows(choose(option))
        values = [p[field] for p in data]
        check('ascending '+name+' and same PIDs', len(data)>=3 and ids(data)==ids(base)
              and values==sorted(values))
    check('invalid menu choice', 'Invalid choice' in choose(99))
    check('exit to shell', 'Exiting taskmanager' in send(9,SHELL))

    # Member 7: kill and statistics from the taskmanager menu, against a
    # real background process started by proctest.
    # xv6 printf writes one character at a time, so the background
    # program's output gets mixed with the shell prompt ("pid 1$ 5").
    # Do not parse it: find the sleeper in taskmanager's own list instead.
    vm.sendline('proctest sleep 1 120 &')
    time.sleep(3)
    vm.sendline('')
    vm.expect(SHELL, timeout=60)
    send('taskmanager', MENU)
    listed = rows(choose(1))
    ours = [p for p in listed if p[4] == 'proctest']
    kids = [p for p in ours if p[1] in {q[0] for q in ours}]
    check('background sleeper listed as SLEEPING',
          len(kids) == 1 and kids[0][2] == 'SLEEPING')
    if len(kids) != 1:
        print('    proctest rows seen:', ours, flush=True)
        send(9, SHELL)
        print(f'{sum(results)} passed, {len(results)-sum(results)} failed')
        return 1
    target = kids[0][0]
    check('statistics option', 'Total:' in choose(8))
    ASK_PID = 'Enter PID to terminate: '
    ASK_YN = r'\[y/n\]: '
    check('kill option refuses init', 'Refused:' in choose(7, ASK_PID, 1))
    check('kill option rejects bad PID', 'Error:' in choose(7, ASK_PID, 'abc'))
    check('kill option rejects missing PID', 'Error:' in choose(7, ASK_PID, 999999))
    send(7, ASK_PID)
    send(target, ASK_YN)
    check('kill option can be cancelled', 'Cancelled.' in send('n', MENU))
    send(7, ASK_PID)
    send(target, ASK_YN)
    check('kill option terminates the sleeper', f'Success: PID {target}' in send('y', MENU))
    zombies = rows(choose(4, '5. ZOMBIE', 5))
    check('killed sleeper is ZOMBIE until its parent waits',
          any(p[0] == target for p in zombies))
    check('exit to shell again', 'Exiting taskmanager' in send(9, SHELL))
    print(f'{sum(results)} passed, {len(results)-sum(results)} failed')
    return 0 if all(results) else 1

def main():
    if not Path('Makefile').exists() or not Path('user/taskmanager.c').exists():
        print('Run from the xv6 project root.')
        return 2
    print('Building and booting xv6. Output goes to xv6-test.log', flush=True)
    with open('xv6-test.log','w',encoding='utf-8') as log:
        vm = pexpect.spawn('make',['qemu'],encoding='utf-8',codec_errors='replace',echo=False)
        vm.logfile_read = log
        try:
            return run(vm)
        except (pexpect.TIMEOUT, pexpect.EOF):
            print('INCOMPLETE: expected prompt missing or QEMU stopped. See xv6-test.log.')
            print(vm.before[-500:])
            return 2
        finally:
            if vm.isalive():
                vm.send('\x01x')
                try:
                    vm.expect(pexpect.EOF,timeout=5)
                except pexpect.TIMEOUT:
                    pass
            vm.close(force=True)

if __name__ == '__main__':
    sys.exit(main())
