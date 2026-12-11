#!/usr/bin/env python3
"""Reads OpenMA's frame-rate logs (OPENMA_DEBUG_FRAME_LOG; docs/framerate.md).

  framelog.py compare <reference.log> <log>...   game frames' state hashes against the reference's
  framelog.py smooth <log>...                    the drawn camera and 'Mech against the game frames' blend
  framelog.py view <log>...                      the 'Mech's motion in the drawn view (camera-relative jitter)
  framelog.py pacing <log>...                    the drawn frames' real pacing and game frames per drawn frame
  framelog.py jumps <log>...                     the nodes drawn unblended (moves over the jump limits)
  framelog.py parts <log>... [--match <text>]    the player vehicle's parts and particles in its drawn frame
                                                 (logged with OPENMA_DEBUG_FRAME_LOG_PARTS): how evenly they move

Options: --from <game frame> --to <game frame> limit the drawn frames looked at (default 1250-2400, the walk of
the scenario tools/framerate/mkplay.py writes).

The log's lines (src/game/app/FrameLog.h):
  G <game frame> t=<ms> dt=<ms> ent=<hash>/<n> scene=<hash>/<n> rnd=<hash> moved=<n> jumps=<n> longest=<d>
    cam=<x y z> mech=<x y z>
   J type=<t> name=<n> parent=<n> move=<d> from=<x y z> to=<x y z> rows=<a>/<b> drawn=on-parent|as-is
                                                                      (one per unblended move)
  D <drawn frame> wall=<s> sim=<s> gf=<game frames> a=<alpha> views=<n> va=<alpha> cam=<x y z> fwd=<x y z>
    mech=<x y z> mfwd=<x y z> mview=<x y z> torso=<x y z> tfwd=<x y z>
   N <serial>:<name> <x y z>                (a part, light or effect node, in the vehicle's drawn frame)
   P <serial>:<effect>/<emitter> <id> <age> <x y z>   (a particle of an effect under the vehicle, the same)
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
                drawn = re.search(r' drawn=(\S+)', line)
                key = ' '.join(line.split()[1:4]) + (' ' + drawn.group(1) if drawn else '')
                count[key] = count.get(key, 0) + 1
        print(f'{path}: {sum(count.values())} unblended moves')
        for key, n in sorted(count.items(), key=lambda kv: -kv[1])[:20]:
            print(f'  {n:6d} {key}')


def parts(paths, lo, hi, match=None):
    """Each part and particle under the player's vehicle where it is drawn, in the vehicle's drawn frame: a part
    moving with the vehicle stays put there (or moves smoothly, animated), a particle moves smoothly. Between two
    game frames a blended state moves at a constant speed, so its speed (units per second of the drawn time) changes
    little from drawn frame to drawn frame; a part or particle that steps at the game frames' 30 Hz while the
    vehicle is drawn blended leads it by up to a game frame's move and falls back at each game frame, a change of
    speed of about that move over a drawn frame's time. Per name (particles per effect and emitter): the tracks,
    the samples, and the mean, p99 and max of that change (|v(t+1) - v(t)|, units/s). Steps over 10 units and
    places over 100 units from the vehicle (a node not placed yet) are left out."""
    for path in paths:
        tracks = {}  # key -> list of (drawn index, drawn time, (x, y, z))
        gf, drawn, tau = 0, 0, 0.0
        for line in open(path):
            if line.startswith('D '):
                p = line.split()
                drawn = int(p[1])
                gf = int(next(x for x in p if x.startswith('gf=')).split('=')[1])
                alpha = float(next(x for x in p if x.startswith('a=')).split('=')[1])
                tau = (gf - 1 + alpha) * T  # the game time drawn
            elif not (lo <= gf <= hi):
                continue
            elif line.startswith(' N '):
                p = line.split()
                key = ('N', ' '.join(p[1:-3]))  # names may hold spaces
                tracks.setdefault(key, []).append((drawn, tau, tuple(map(float, p[-3:]))))
            elif line.startswith(' P '):
                p = line.split()
                key = ('P', ' '.join(p[1:-5]), p[-5])
                tracks.setdefault(key, []).append((drawn, tau, tuple(map(float, p[-3:]))))
        by_name = {}
        for key, rows in tracks.items():
            name = key[1].split(':', 1)[1] if ':' in key[1] else key[1]
            if match and match not in name:
                continue
            entry = by_name.setdefault((key[0], name), {'tracks': 0, 'dv': []})
            entry['tracks'] += 1
            for (i0, t0, a), (i1, t1, b), (i2, t2, c) in zip(rows, rows[1:], rows[2:]):
                # a placement (a node attached before its matrix is computed, drawn where it was: at the world's
                # origin, far from the vehicle) is no jitter
                if (i1 != i0 + 1 or i2 != i1 + 1 or not (t1 > t0 and t2 > t1) or norm(sub(b, a)) >= 10
                        or norm(sub(c, b)) >= 10 or max(norm(a), norm(b), norm(c)) >= 100):
                    continue
                v0 = tuple(x / (t1 - t0) for x in sub(b, a))
                v1 = tuple(x / (t2 - t1) for x in sub(c, b))
                entry['dv'].append(norm(sub(v1, v0)))
        print(f'{path}: change of the drawn speed in the vehicle\'s frame (units/s) from drawn frame to drawn frame')
        for (kind, name), e in sorted(by_name.items(), key=lambda kv: -max(kv[1]['dv'], default=0)):
            dv = sorted(e['dv'])
            if not dv:
                continue
            print(f'  {kind} {name:60s} tracks={e["tracks"]:5d} n={len(dv):7d} mean={sum(dv) / len(dv):8.3f} '
                  f'p99={dv[len(dv) * 99 // 100]:8.3f} max={dv[-1]:8.3f}')


def main(argv):
    lo, hi, args, match = 1250, 2400, [], None
    i = 0
    while i < len(argv):
        if argv[i] == '--match':
            match = argv[i + 1]
            i += 2
        elif argv[i] == '--from':
            lo = int(argv[i + 1])
            i += 2
        elif argv[i] == '--to':
            hi = int(argv[i + 1])
            i += 2
        else:
            args.append(argv[i])
            i += 1
    commands = {'compare': compare, 'smooth': smooth, 'view': view, 'pacing': pacing, 'jumps': jumps,
                'parts': parts}
    if len(args) < 2 or args[0] not in commands:
        print(__doc__)
        return 2
    if args[0] == 'parts':
        parts(args[1:], lo, hi, match)
    else:
        commands[args[0]](args[1:], lo, hi)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
