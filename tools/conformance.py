#!/usr/bin/env python3
"""Fallout Tactics conformance harness (REPO_RULES section 9).

Two fixed corpora, one pass/fail count each, compared against the committed
baseline in conformance.json; a regression fails the run. The shape is Red
Alert 2's tools/conformance.py.

* **Boot milestones**: a headless run of ft.exe driven by
  tools/scripts/to_mission.args (from a fresh start to the first mission),
  scored by the lines the host and the game print at each stage. The original
  game is the ground truth: each milestone is something it does on that path.
* **Lift health**: from the generated tree. Lift errors, bodies with no
  terminator, and RECOMP_ITAIL labels that cannot resolve at run time (their
  target is not in the dispatch table).

The game is not in the repo. Without game/ and a build this skips with a
message and exits 0, so it can sit in CI without the corpus.

    py -3 tools/conformance.py              # run, compare, print the table
    py -3 tools/conformance.py --update     # ...and accept the result as the baseline

The run's whole output is kept in work/conformance.log.

--exe or FT_EXE picks another build (default build/ft.exe, else build-farm/ft.exe).
"""
import argparse
import glob
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOST = os.environ.get('FT_EXE') or next(
    (p for p in (os.path.join(ROOT, 'build', 'ft.exe'), os.path.join(ROOT, 'build-farm', 'ft.exe'))
     if os.path.exists(p)), os.path.join(ROOT, 'build', 'ft.exe'))
GEN = os.path.join(ROOT, 'src', 'recomp', 'gen')
STATS = os.path.join(ROOT, 'work', 'lift_stats.json')
BASELINE = os.path.join(ROOT, 'conformance.json')
SCRIPT = os.path.join(ROOT, 'tools', 'scripts', 'to_mission.args')

# (name, what is printed when it is reached). Order is boot order.
MILESTONES = [
    ('image mapped and imports bound', r'guest exe '),
    ('entry point entered', r'entering 0x007A441C'),
    ('game init', r'\[game\]\s+GameApplication::init\(\)'),
    ('window created', r'\[headless\] CreateWindowExA\('),
    ('primary surface created', r'primary -> 0x00000000'),
    ('Miles started', r'\[miles\] AIL_startup -> 1'),
    # Bink plays the intro into the primary; --record samples it.
    ('the picture moves (5+ distinct frames sampled)', None),
    ('main menu music', r'AIL_open_stream\([^)]*MX_ENV_MENU_MAIN'),
    ('first mission loaded (its music)', r'AIL_open_stream\([^)]*/music/mission/'),
]


def distinct_frames(out):
    return len(set(re.findall(r'\[record\] frame \d+ checksum ([0-9A-F]{8})', out)))


def boot(seconds):
    cmd = [HOST, '--headless', '--run', '--mute', '--debuglog', '--watchdog', str(seconds),
           '--record', os.path.join(ROOT, 'work', 'conformance.mp4'), '--args', SCRIPT,
           '--', '-window', '-dx3']
    try:
        p = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, errors='replace',
                           timeout=seconds + 60)
        out, code = p.stdout + p.stderr, p.returncode
    except subprocess.TimeoutExpired as e:
        out, code = (e.stdout or '') + (e.stderr or ''), 'timeout'
        out = out if isinstance(out, str) else out.decode(errors='replace')
    with open(os.path.join(ROOT, 'work', 'conformance.log'), 'w', encoding='utf-8') as f:
        f.write(out)                    # the evidence when a milestone is missed
    passed = [name for name, pat in MILESTONES
              if (re.search(pat, out) if pat else distinct_frames(out) >= 5)]
    last = [l for l in out.splitlines() if l.startswith(('===', '[not-lifted]', '[watchdog]'))]
    return passed, code, last[:2]


def lift_health():
    stats = json.load(open(STATS))
    disp = set(re.findall(r'\{ 0x([0-9A-F]{8})u,', open(os.path.join(GEN, 'recomp_dispatch.c')).read()))
    unresolved = sum(1 for fn in glob.glob(os.path.join(GEN, 'recomp_0*.c'))
                     for t in re.findall(r'L_([0-9A-F]{8}): RECOMP_ITAIL', open(fn).read())
                     if t not in disp)
    return {'lifted': stats['lifted'], 'errors': stats['errors'],
            'no_terminator': stats['no_terminator'], 'unresolved_itail': unresolved}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--update', action='store_true', help='accept this run as the baseline')
    ap.add_argument('--exe', help='the host to test (else FT_EXE, build/ft.exe, build-farm/ft.exe)')
    ap.add_argument('--seconds', type=int, default=90,
                    help='headless run length (the script reaches the mission by about 60 s)')
    args = ap.parse_args()
    global HOST
    HOST = args.exe or HOST
    if not (os.path.exists(HOST) and os.path.isdir(os.path.join(ROOT, 'game'))):
        print('conformance: skipped -- needs game/ (your copy) and build/ft.exe '
              '(README, Building from source)')
        return 0

    passed, code, last = boot(args.seconds)
    health = lift_health()
    now = {'milestones': len(passed), 'of': len(MILESTONES), **health}
    base = json.load(open(BASELINE)) if os.path.exists(BASELINE) else None

    print('boot milestones: %d/%d  (exit %s)' % (len(passed), len(MILESTONES), code))
    for name, _ in MILESTONES:
        print('  [%s] %s' % ('x' if name in passed else ' ', name))
    for l in last:
        print('  stopped: ' + l)
    print('lift: %(lifted)d functions, %(errors)d errors, %(no_terminator)d with no '
          'terminator, %(unresolved_itail)d unresolvable ITAIL labels' % health)

    worse = []
    if base:
        if now['milestones'] < base['milestones']:
            worse.append('milestones %d -> %d' % (base['milestones'], now['milestones']))
        for k in ('errors', 'no_terminator', 'unresolved_itail'):
            if now[k] > base[k]:
                worse.append('%s %d -> %d' % (k, base[k], now[k]))
    if args.update or not base:
        json.dump(now, open(BASELINE, 'w'), indent=1)
        print('baseline written to ' + os.path.basename(BASELINE))
    if worse:
        print('REGRESSION: ' + '; '.join(worse))
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
