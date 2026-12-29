#!/usr/bin/env python3
"""Log a Godwit board's memory use, to find how much RAM it really needs.

Runs on the board (Python standard library only) and appends one JSON object
per line to a log file:

  {"t": ..., "kind": "sys", ...}   every --interval seconds: system totals
  {"t": ..., "kind": "units", ...} every --breakdown seconds and at every new
                                   peak: memory per systemd unit (summed PSS)

"used" is MemTotal - MemAvailable: memory that can't be handed to a program
without taking it from another. That is the figure to size the RAM by.

Start it detached so it survives the SSH session, writing to /data (not
/tmp: /tmp is in RAM and would skew the numbers):

  systemd-run --unit=godwit-memwatch --nice=10 \\
      python3 /data/memwatch/memwatch.py --out /data/memwatch/log.jsonl

Stop it with `systemctl stop godwit-memwatch`. Read the log with
memwatch-report.py.
"""
import argparse
import json
import os
import time

MEMINFO_KEYS = (
    'MemTotal', 'MemFree', 'MemAvailable', 'Cached', 'Shmem', 'AnonPages',
    'Slab', 'SUnreclaim', 'Unevictable', 'Committed_AS', 'KernelStack',
    'PageTables', 'CmaTotal', 'CmaFree', 'SwapTotal', 'SwapFree',
)
# Counters that show a box short of memory: direct reclaim stalls, pages
# scanned by direct reclaim, major faults (re-reading evicted file pages)
# and programs the kernel killed.
VMSTAT_KEYS = ('allocstall_normal', 'allocstall_movable', 'pgscan_direct',
               'pgmajfault', 'oom_kill', 'workingset_refault_file')
PEAK_STEP = 16 * 1024                       # kB


def meminfo():
    out = {}
    with open('/proc/meminfo') as f:
        for line in f:
            k, v = line.split(':', 1)
            if k in MEMINFO_KEYS:
                out[k] = int(v.split()[0])          # kB
    return out


def vmstat():
    out = {}
    with open('/proc/vmstat') as f:
        for line in f:
            k, v = line.split()
            if k in VMSTAT_KEYS:
                out[k] = int(v)
    return out


def dmabuf_total():
    """Bytes in DMA buffers (NPU model, GPU and display buffers). Needs
    debugfs; overlaps with Shmem and with the PSS of the process that maps
    them, so it is logged for reference, not added to anything."""
    try:
        with open('/sys/kernel/debug/dma_buf/bufinfo') as f:
            last = ''
            for line in f:
                if line.startswith('Total '):
                    last = line
        # "Total 7 objects, 972943360 bytes"
        return int(last.split(',')[1].split()[0]) if last else None
    except (OSError, ValueError, IndexError):
        return None


def unit_of(pid):
    """The systemd unit (or slice/scope) a process belongs to."""
    try:
        with open('/proc/%s/cgroup' % pid) as f:
            path = f.read().strip().split('::', 1)[-1]
    except OSError:
        return None
    parts = [p for p in path.split('/') if p]
    if not parts:
        return 'kernel'
    for p in reversed(parts):
        if p.endswith(('.service', '.scope')):
            return p
    return parts[-1]


def units():
    """Sum each process's PSS (its fair share of shared pages) by unit, in kB."""
    per_unit, per_proc = {}, []
    for pid in os.listdir('/proc'):
        if not pid.isdigit():
            continue
        try:
            with open('/proc/%s/smaps_rollup' % pid) as f:
                pss = next((int(l.split()[1]) for l in f if l.startswith('Pss:')), 0)
            with open('/proc/%s/comm' % pid) as f:
                comm = f.read().strip()
        except (OSError, StopIteration, ValueError):
            continue                      # kernel thread or process gone
        if not pss:
            continue
        u = unit_of(pid) or '?'
        per_unit[u] = per_unit.get(u, 0) + pss
        per_proc.append((pss, comm, int(pid), u))
    per_proc.sort(reverse=True)
    return per_unit, [{'pss': p, 'comm': c, 'pid': i, 'unit': u} for p, c, i, u in per_proc[:12]]


def tmpfs_used():
    """kB used on in-memory filesystems (/tmp, /run, /dev/shm and the /etc,
    /var overlays' upper layers): files there are RAM, counted in Shmem."""
    out = {}
    with open('/proc/mounts') as f:
        for line in f:
            dev, mnt, fstype = line.split()[:3]
            if fstype == 'tmpfs':
                try:
                    s = os.statvfs(mnt)
                    used = (s.f_blocks - s.f_bfree) * s.f_frsize // 1024
                    if used:
                        out[mnt] = used
                except OSError:
                    pass
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--out', required=True, help='log file (JSON lines), appended to')
    ap.add_argument('--interval', type=float, default=1.0, help='seconds between system samples (1)')
    ap.add_argument('--breakdown', type=float, default=30.0, help='seconds between per-unit samples (30)')
    a = ap.parse_args()

    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    peak = 0
    next_breakdown = 0.0
    with open(a.out, 'a', buffering=1) as log:
        with open('/proc/sys/kernel/random/boot_id') as f:
            boot = f.read().strip()
        with open('/proc/cmdline') as f:
            cmdline = f.read().strip()
        log.write(json.dumps({'t': time.time(), 'kind': 'start', 'boot_id': boot,
                              'cmdline': cmdline, 'host': os.uname().nodename}) + '\n')
        while True:
            t = time.time()
            m = meminfo()
            used = m['MemTotal'] - m['MemAvailable']
            rec = {'t': round(t, 1), 'kind': 'sys', 'used': used, **m, **vmstat()}
            d = dmabuf_total()
            if d is not None:
                rec['dmabuf'] = d // 1024
            log.write(json.dumps(rec) + '\n')
            # A breakdown at each new peak, but only when the peak has grown by
            # PEAK_STEP since the last one, so a slow creep doesn't take one
            # every second.
            new_peak = used > peak + PEAK_STEP
            if new_peak:
                peak = used
            if new_peak or t >= next_breakdown:
                per_unit, top = units()
                log.write(json.dumps({'t': round(t, 1), 'kind': 'units', 'used': used,
                                      'peak': new_peak, 'units': per_unit, 'top': top,
                                      'tmpfs': tmpfs_used()}) + '\n')
                next_breakdown = t + a.breakdown
            time.sleep(max(0.0, a.interval - (time.time() - t)))


if __name__ == '__main__':
    main()
