#!/usr/bin/env python3
"""Summarise a memwatch.py log: the peak, what held the memory at the peak,
each unit's own peak, signs of memory shortage, and a minute-by-minute
timeline.

  python3 memwatch-report.py log.jsonl [--from HH:MM] [--to HH:MM] [--timeline]

Runs anywhere with Python 3 (on the board or on a computer with a copy of
the log). Times are shown in the box's local time zone when run on the box.
"""
import argparse
import json
import time


def mb(kb):
    return '%7.0f MB' % (kb / 1024)


def hhmm(t):
    return time.strftime('%H:%M:%S', time.localtime(t))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('log')
    ap.add_argument('--from', dest='frm', help='start time HH:MM (local)')
    ap.add_argument('--to', help='end time HH:MM (local)')
    ap.add_argument('--timeline', action='store_true', help='print the peak of each minute')
    a = ap.parse_args()

    def in_range(t):
        s = time.strftime('%H:%M', time.localtime(t))
        return (not a.frm or s >= a.frm) and (not a.to or s <= a.to)

    sys_recs, unit_recs, starts = [], [], []
    with open(a.log) as f:
        for line in f:
            try:
                r = json.loads(line)
            except ValueError:
                continue                    # a line cut off by a power-off
            if not in_range(r['t']):
                continue
            {'sys': sys_recs, 'units': unit_recs, 'start': starts}.get(r['kind'], []).append(r)
    if not sys_recs:
        print('no samples in range')
        return

    total = sys_recs[0]['MemTotal']
    peak = max(sys_recs, key=lambda r: r['used'])
    low_free = min(sys_recs, key=lambda r: r['MemAvailable'])
    span = sys_recs[-1]['t'] - sys_recs[0]['t']
    print('Samples %d over %.1f h (%s to %s), %d boot(s)' % (
        len(sys_recs), span / 3600, hhmm(sys_recs[0]['t']), hhmm(sys_recs[-1]['t']), len(starts)))
    for s in starts:
        mem = [w for w in s.get('cmdline', '').split() if w.startswith('mem=')]
        print('  boot at %s%s' % (hhmm(s['t']), ('  (' + mem[0] + ')') if mem else ''))
    print('RAM the kernel sees: %s' % mb(total).strip())
    print()
    print('Peak in use (MemTotal - MemAvailable): %s at %s' % (mb(peak['used']).strip(), hhmm(peak['t'])))
    print('  of which programs (AnonPages) %s, shared/tmpfs/GPU-NPU (Shmem) %s,' % (
        mb(peak['AnonPages']).strip(), mb(peak['Shmem']).strip()))
    print('  kernel (Slab unreclaimable + stacks + page tables) %s' % mb(
        peak['SUnreclaim'] + peak['KernelStack'] + peak['PageTables']).strip())
    if 'dmabuf' in peak:
        print('  DMA buffers (NPU model, GPU, display; inside the figures above) %s' % mb(peak['dmabuf']).strip())
    print('Lowest MemAvailable: %s at %s' % (mb(low_free['MemAvailable']).strip(), hhmm(low_free['t'])))
    print('Page cache at the peak (files, mostly reclaimable): %s' % mb(peak['Cached']).strip())

    # Breakdown nearest the peak.
    if unit_recs:
        near = min(unit_recs, key=lambda r: abs(r['t'] - peak['t']))
        print()
        print('Per unit at %s (PSS, %.0f s from the peak):' % (hhmm(near['t']), abs(near['t'] - peak['t'])))
        for u, kb in sorted(near['units'].items(), key=lambda x: -x[1])[:12]:
            print('  %s  %s' % (mb(kb), u))
        if near.get('tmpfs'):
            print('In-memory filesystems:')
            for m, kb in sorted(near['tmpfs'].items(), key=lambda x: -x[1]):
                print('  %s  %s' % (mb(kb), m))

        # Each unit's own peak across the log.
        unit_peak = {}
        for r in unit_recs:
            for u, kb in r['units'].items():
                if kb > unit_peak.get(u, (0, 0))[0]:
                    unit_peak[u] = (kb, r['t'])
        print()
        print("Each unit's own peak:")
        for u, (kb, t) in sorted(unit_peak.items(), key=lambda x: -x[1][0])[:15]:
            print('  %s  %s  (%s)' % (mb(kb), u, hhmm(t)))

    # Signs of shortage: counters that grew during the log.
    first, last = sys_recs[0], sys_recs[-1]
    print()
    print('Shortage counters (growth over the log; all near 0 means no pressure):')
    for k in ('oom_kill', 'allocstall_normal', 'allocstall_movable', 'pgscan_direct',
              'workingset_refault_file', 'pgmajfault'):
        if k in last and k in first:
            print('  %-24s %d' % (k, last[k] - first[k]))
    if last.get('oom_kill', 0) - first.get('oom_kill', 0):
        print('  ** the kernel killed a program: journalctl -k | grep -i "out of memory"')

    if a.timeline:
        print()
        print('Minute by minute (peak in use, lowest available):')
        cur, hi, lo = None, 0, None
        for r in sys_recs:
            m = time.strftime('%H:%M', time.localtime(r['t']))
            if m != cur and cur is not None:
                print('  %s  %s  %s' % (cur, mb(hi), mb(lo)))
                hi, lo = 0, None
            cur = m
            hi = max(hi, r['used'])
            lo = r['MemAvailable'] if lo is None else min(lo, r['MemAvailable'])
        print('  %s  %s  %s' % (cur, mb(hi), mb(lo)))


if __name__ == '__main__':
    main()
