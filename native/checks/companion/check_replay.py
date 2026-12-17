#!/usr/bin/env nix-shell
#!nix-shell -i python3 -p python3
"""Compare a captured v1 stream with an independent ALADDIN_DEV_TRACE=1 replay.

The replay should move through at least two level IDs. Pass --identity LOG for
an off run of the same route made with ALADDIN_DEV_STATE_HASH=1 in both runs.
"""
import argparse
import json
import re
from pathlib import Path


def check(frames, log, other_log):
    trace = {}
    for match in re.finditer(r'^u=(\d+) level=(\d+) x=(\d+) y=(\d+) health=(\d+) lives=(\d+) scroll=(\d+) scrolly=(\d+)', log, re.M):
        u, *state = map(int, match.groups())
        trace[u] = state
    levels, xs = set(), set()
    matched = 0
    for f in frames:
        # Trace is the end of step N; a socket snapshot is the start of N+1.
        state = trace.get(f['update'] - 1)
        assert f['version'] == 1
        if state is None:
            continue  # e.g. native save load: update ends without a game step
        level, x, y, hp, lives, scroll_x, scroll_y = state
        assert level == f['level_id'], f
        levels.add(level)
        if not f['player']:
            continue
        p, box = f['player'], f['view']
        assert (p['x'] & 65535, p['y']) == (x & 65535, y & 65535), f
        assert (f['hud']['health'], f['hud']['lives']) == (hp, lives), f
        assert box['x'] == (scroll_x & 65535) - (box['w'] - 256) // 2, f
        assert box['y'] == (scroll_y & 65535) - (box['h'] - 224) // 2, f
        xs.add(p['x'])
        matched += 1
    assert matched >= 100 and len(xs) > 10, 'replay did not show enough movement'
    assert len(levels) >= 2, 'no verified level change'
    print(f'{len(frames)} frames; {matched} matched player and view positions; {len(xs)} distinct x; level IDs {sorted(levels)}')
    if other_log:
        hashes = re.findall(r'^hash u=(\d+) ([\da-f]{16})$', log, re.M)
        other = re.findall(r'^hash u=(\d+) ([\da-f]{16})$', other_log, re.M)
        assert hashes == other, 'on/off state hash mismatch'
        connected = {f['update'] for f in frames}
        longest = streak = 0
        previous = -2
        for u, _ in hashes:
            u = int(u)
            if u not in connected:
                continue
            streak = streak + 1 if u == previous + 1 else 1
            longest = max(streak, longest)
            previous = u
        assert longest >= 3000, 'need >=3000 consecutive hashes with a connected reader'
        print(f'{len(hashes)} identical ordered update hashes, {longest} consecutive with a reader')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', type=Path)
    parser.add_argument('game_log', type=Path)
    parser.add_argument('--identity', type=Path)
    args = parser.parse_args()
    check([json.loads(line) for line in args.capture.read_text().splitlines()], args.game_log.read_text(),
          args.identity.read_text() if args.identity else None)
