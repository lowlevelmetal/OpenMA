#!/usr/bin/env python3
"""Reads OpenMA's frame-rate logs (OPENMA_DEBUG_FRAME_LOG; docs/framerate.md).

  framelog.py compare <reference.log> <log>...   game frames' state hashes against the reference's
  framelog.py smooth <log>...                    the drawn camera and 'Mech against the game frames' blend
  framelog.py view <log>...                      the 'Mech's motion in the drawn view (camera-relative jitter)
  framelog.py pacing <log>...                    the drawn frames' real pacing and game frames per drawn frame
  framelog.py jumps <log>...                     the nodes drawn unblended (moves over the jump limits)

Options: --from <game frame> --to <game frame> limit the drawn frames looked at (default 1250-2400, the walk of
the scenario tools/framerate/mkplay.py writes).

The log's lines (src/game/app/FrameLog.h):
  G <game frame> t=<ms> dt=<ms> ent=<hash>/<n> scene=<hash>/<n> rnd=<hash> moved=<n> jumps=<n> longest=<d>
    cam=<x y z> mech=<x y z>
   J type=<t> name=<n> parent=<n> move=<d> from=<x y z> to=<x y z> rows=<a>/<b>     (one per unblended move)
  D <drawn frame> wall=<s> sim=<s> gf=<game frames> a=<alpha> views=<n> va=<alpha> cam=<x y z> fwd=<x y z>
    mech=<x y z> mfwd=<x y z> mview=<x y z> torso=<x y z> tfwd=<x y z>
"""
import math
import re
import statistics
import sys

T = 1001.0 / 30000.0
NUM = r'(-?[\d.]+(?:e-?\d+)?)'


def vec_field(line, key):
    m = re.search(r' ' + key + '=' + ' '.join([NUM] * 3), line)
    return tuple(map(float, m.groups())) if m else None


def parse(path):
    games, drawn, jumps = {}, [], []
    current = 0
    for line in open(path):
        if line.startswith('G '):
            p = line.split()
            current = int(p[1])
            kv = dict(x.split('=', 1) for x in p[2:] if '=' in x)
            games[current] = {'hash': (kv.get('t'), kv.get('dt'), kv.get('ent'), kv.get('scene'), kv.get('rnd')),
                              'cam': vec_field(line, 'cam'), 'mech': vec_field(line, 'mech')}
        elif line.startswith(' J '):
            jumps.append((current, line.strip()))
        elif line.startswith('D '):
            p = line.split()
            kv = dict(x.split('=', 1) for x in p[2:] if '=' in x and not x.startswith(('cam=', 'mech=')))
            drawn.append({'i': int(p[1]), 'wall': float(kv['wall']), 'sim': float(kv['sim']), 'gf': int(kv['gf']),
                          'a': float(kv['a']), 'cam': vec_field(line, 'cam'), 'mech': vec_field(line, 'mech'),
                          'mview': vec_field(line, 'mview')})
    return games, drawn, jumps


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def norm(a):
    return math.sqrt(sum(x * x for x in a))


def lerp(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def compare(paths, lo, hi):
    ref, _, _ = parse(paths[0])
    for path in paths[1:]:
        games, _, _ = parse(path)
        common = sorted(set(ref) & set(games))
        diff = [g for g in common if ref[g]['hash'] != games[g]['hash']]
        first = f' first difference at game frame {diff[0]}' if diff else ''
        print(f'{path}: {len(common)} game frames in common, {len(diff)} differ{first}')


def smooth(paths, lo, hi):
    for path in paths:
        games, drawn, _ = parse(path)
        rows = [d for d in drawn if lo <= d['gf'] <= hi and d['gf'] - 1 in games and d['gf'] in games]
        out = [f'{path}: drawn={len(rows)}']
        back, step_err, prev = 0, 0.0, None
        for d in rows:
            d['tau'] = (d['gf'] - 1 + d['a']) * T  # the game time drawn
            if prev is not None:
                if d['tau'] < prev['tau'] - 1e-9:
                    back += 1
                step_err = max(step_err, abs((d['tau'] - prev['tau']) - (d['sim'] - prev['sim'])))
            prev = d
        out.append(f'alpha_back={back} drawn_time_vs_real_max_ms={step_err * 1000:.4f}')
        for key in ('cam', 'mech'):
            kinds = {'blended': 0, 'current': 0, 'other': 0}
            err, changes, pairs, last = [], 0, 0, None
            for d in rows:
                a, b, c = games[d['gf'] - 1][key], games[d['gf']][key], d[key]
                if a is None or b is None or c is None:
                    last = None
                    continue
                e = norm(sub(c, lerp(a, b, d['a'])))
                err.append(e)
                if norm(sub(b, a)) > 1e-4:
                    kinds['blended' if e < 2e-3 else ('current' if norm(sub(c, b)) < 2e-3 else 'other')] += 1
                # the velocity of a linear blend is constant inside a game interval
                if last is not None and d['tau'] > last['tau']:
                    v = tuple(x / (d['tau'] - last['tau']) for x in sub(c, last[key]))
                    d['v' + key], d['vgf' + key] = v, last['gf']
                    if last.get('v' + key) and last.get('vgf' + key) == d['gf'] == last['gf']:
                        gv = tuple(x / T for x in sub(b, a))
                        if norm(gv) > 0.5:
                            pairs += 1
                            if norm(sub(v, last['v' + key])) > max(0.1 * norm(gv), 1e-3 / (d['tau'] - last['tau'])):
                                changes += 1
                last = d
            if err:
                err.sort()
                out.append(f'{key}: {kinds} err_mean={sum(err) / len(err):.5f} err_max={err[-1]:.5f} '
                           f'speed_changes_in_interval={changes}/{pairs}')
        print(' '.join(out))


def view(paths, lo, hi):
    for path in paths:
        _, drawn, _ = parse(path)
        rows = [(d['sim'], d['mview']) for d in drawn if lo <= d['gf'] <= hi and d['mview'] is not None]
        steps = [(s1 - s0, sub(p1, p0)) for (s0, p0), (s1, p1) in zip(rows, rows[1:]) if s1 > s0]
        if len(steps) < 3:
            print(path, 'too few frames')
            continue
        rev = sum(1 for (_, a), (_, b) in zip(steps, steps[1:]) for k in (0, 2)
                  if abs(a[k]) > 1e-3 and abs(b[k]) > 1e-3 and (a[k] > 0) != (b[k] > 0))
        length = sum(norm(d) for _, d in steps)
        w = max(1, int(round(0.1 / statistics.median(dt for dt, _ in steps))))
        sm = [tuple(sum(r[1][k] for r in rows[i:i + w]) / w for k in range(3)) for i in range(0, len(rows) - w, w)]
        slen = sum(norm(sub(q, p)) for p, q in zip(sm, sm[1:]))
        speeds = sorted(norm((d[0], 0.0, d[2])) / dt for dt, d in steps)
        print(f'{path}: drawn={len(rows)} reversals_per_1000={1000 * rev / len(steps):.1f} '
              f'path_over_smoothed={length / max(slen, 1e-9):.3f} '
              f'view_speed_median={statistics.median(speeds):.3f} p95={speeds[len(speeds) * 95 // 100]:.3f}')


def pacing(paths, lo, hi):
    for path in paths:
        _, drawn, _ = parse(path)
        rows = [d for d in drawn if lo <= d['gf'] <= hi]
        if len(rows) < 3:
            print(path, 'too few frames')
            continue
        # the real time the clock was told each frame (the loop's tick, right after the previous present)
        dts = [(b['sim'] - a['sim']) * 1000 for a, b in zip(rows, rows[1:])]
        per = {}
        for a, b in zip(rows, rows[1:]):
            per[b['gf'] - a['gf']] = per.get(b['gf'] - a['gf'], 0) + 1
        s = sorted(dts)
        secs = rows[-1]['sim'] - rows[0]['sim']
        med = statistics.median(dts)
        print(f'{path}: drawn_fps={len(dts) / secs:.1f} game_fps={(rows[-1]["gf"] - rows[0]["gf"]) / secs:.3f} '
              f'ms mean={statistics.mean(dts):.3f} sd={statistics.pstdev(dts):.3f} p1={s[len(s) // 100]:.3f} '
              f'p99={s[len(s) * 99 // 100]:.3f} max={s[-1]:.3f} hitches(>2x median+4ms)='
              f'{sum(1 for d in dts if d > 2 * med + 4)} game_frames_per_drawn={dict(sorted(per.items()))}')


def jumps(paths, lo, hi):
    for path in paths:
        _, _, js = parse(path)
        count = {}
        for gf, line in js:
            if lo <= gf <= hi:
                key = ' '.join(line.split()[1:4])
                count[key] = count.get(key, 0) + 1
        print(f'{path}: {sum(count.values())} unblended moves')
        for key, n in sorted(count.items(), key=lambda kv: -kv[1])[:20]:
            print(f'  {n:6d} {key}')


def main(argv):
    lo, hi, args = 1250, 2400, []
    i = 0
    while i < len(argv):
        if argv[i] == '--from':
            lo = int(argv[i + 1])
            i += 2
        elif argv[i] == '--to':
            hi = int(argv[i + 1])
            i += 2
        else:
            args.append(argv[i])
            i += 1
    commands = {'compare': compare, 'smooth': smooth, 'view': view, 'pacing': pacing, 'jumps': jumps}
    if len(args) < 2 or args[0] not in commands:
        print(__doc__)
        return 2
    commands[args[0]](args[1:], lo, hi)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
