# memwatch: how much RAM a Godwit board needs

Two small scripts, Python standard library only, for working out the
smallest RAM a board can be bought with and how much headroom each size
leaves.

| File | Runs on | What it does |
|---|---|---|
| `memwatch.py` | the board | Logs memory once a second, and a per-service breakdown every 30 s and at every new peak, to a JSON-lines file |
| `memwatch-report.py` | the board or a computer | Prints the peak, what held the memory at the peak, each service's own peak, signs of shortage, and optionally a minute-by-minute timeline |

## What it measures

- **In use** = `MemTotal - MemAvailable`: memory that can't be given to a
  program without taking it from another. The peak of this is the figure
  to size the RAM by.
- **Per service**: each process's PSS (its fair share of pages it shares
  with others), summed by the systemd unit it belongs to. Godwit's kernels
  have no memory cgroups, so systemd can't report this itself.
- **DMA buffers** (`dmabuf`): the NPU's language model, GPU and display
  buffers. They are already inside the other figures (mostly `Shmem` and the
  language model's PSS); logged for reference.
- **Shortage counters** from `/proc/vmstat`: `oom_kill` (the kernel killed a
  program), `allocstall_*` and `pgscan_direct` (programs had to wait while
  the kernel freed memory), `workingset_refault_file` and `pgmajfault`
  (files read again from disk because their cached pages had been dropped).
  On a box with enough RAM these stay near zero.

Page cache (`Cached`) is not counted as in use: the kernel gives it back
when a program needs memory. A smaller box keeps less of the map and search
data cached, so it reads the NVMe drive more often; the refault counter
shows how much.

## Running it

From the repo's `os/` folder, with `BOX=root@<the board's address>`:

```sh
ssh $BOX mkdir -p /data/memwatch
ssh $BOX 'cat > /data/memwatch/memwatch.py' < tools/memwatch/memwatch.py
ssh $BOX 'cat > /data/memwatch/memwatch-report.py' < tools/memwatch/memwatch-report.py
ssh $BOX 'systemd-run --unit=godwit-memwatch --nice=10 python3 /data/memwatch/memwatch.py --out /data/memwatch/$(hostname)-$(date +%Y%m%d).jsonl'
```

It writes to `/data`, not `/tmp`: `/tmp` is in RAM and would count against
the measurement. A day of logging is about 50 MB. It stops when the board
restarts; start it again after each boot (it appends to the same file and
notes the boot, including any `mem=` limit).

Report:

```sh
ssh $BOX 'python3 /data/memwatch/memwatch-report.py /data/memwatch/<file>.jsonl --timeline'
```

`--from HH:MM --to HH:MM` limits it to one test. Stop logging with
`ssh $BOX systemctl stop godwit-memwatch`.

## Test checklist

Run these with the logger on, noting the time of each so the report can be
cut by `--from`/`--to`. Do the heavy ones together: memory adds up.

1. Two minutes idle on the home screen, after a cold start.
2. Map: pan and zoom across a wide area for two minutes.
3. Music playing, map on screen.
4. With map and music running: the wake word and a command, then a question
   that gets a long spoken answer from the language model.
5. Dictation (Whisper), with map and music running.
6. Route planning and address search, on a board that has the routing and
   search data (search runs as a separate Java service, up to a 2 GB heap).
7. Photos, and a video playing.
8. Radio, and Aircraft and Ships (US only, needs the SDR dongle).
9. The camera, if fitted.
10. Leave it in normal use for the rest of the day.

## Testing a smaller variant on a bigger box

The kernel option `mem=` makes a board use less RAM than it has, which shows
directly whether a smaller variant copes. Add it to the `append` line in the
boot partition's `extlinux/extlinux.conf` for one boot (for example
`mem=4G` on a 16 GB box to stand in for a 4 GB one), run the checklist with
the logger on, then remove it again. Two things differ from a real smaller
board: the memory layout is not identical, and the reserved areas (CMA, the
boot log) stay the same size, so treat a close result as close.
