"""Replay an mGBA ruleset 5 capture through the native simulation."""
import json
import subprocess
import sys
from pathlib import Path

runs = json.loads(Path(sys.argv[2]).read_text())
if len(runs) != 2 or {r['category'] for r in runs} != {'classic', 'gale'}:
    raise ValueError('Expected both classes')
fields = ('tick', 'rawY', 'rawVelocity', 'rawDistance', 'score', 'acornScore', 'hearts', 'passes')
with subprocess.Popen([sys.argv[1]], stdin=subprocess.PIPE, text=True) as process:
    with process.stdin as stream:
        for cls, run in enumerate(sorted(runs, key=lambda r: r['category'])):
            if run['ruleset'] != 5 or type(run['seed']) is not int or not run['trace']:
                raise ValueError('Invalid ruleset, seed or trace')
            print(cls, run['seed'], len(run['trace']), file=stream)
            for frame in run['trace']:
                if type(frame['flap']) is not bool or any(type(frame[f]) is not int for f in fields):
                    raise ValueError('Invalid frame')
                print(frame['tick'], int(frame['flap']), *(frame[f] for f in fields[1:]), file=stream)
    sys.exit(process.wait())
