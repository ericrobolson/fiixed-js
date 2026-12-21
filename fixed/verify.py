"""Run deterministic reference vectors with the same mpmath version as generate.py."""
from pathlib import Path
from tempfile import TemporaryDirectory
import random
import subprocess
import sys
import mpmath as mp

mp.mp.dps = 90
rng = random.Random(0x4816)
unit = 65536
limit = 1 << 63


def literal(raw):
    if raw >= limit:
        return 'Infinity'
    if raw < -limit:
        return '-Infinity'
    # Exact decimal input, including the low bits near the range limits.
    a = abs(raw)
    return ('-' if raw < 0 else '') + f'{a//unit}.{a%unit*5**16:016d}'


def rounded(value):
    return int(mp.nint(value * unit))


lines = ['function eq(a,b,i){if(a!==b) throw Error(i+" got "+a+" expected "+b)}']
for i in range(1200):
    x = rng.randrange(-limit, limit)
    y = rng.randrange(-limit, limit) if i % 2 else rng.randrange(-unit, unit)
    a, b = mp.mpf(x)/unit, mp.mpf(y)/unit
    for op, val in [('+', a+b), ('-', a-b), ('*', a*b), ('/', a/b)]:
        lines.append(f'eq(({literal(x)}) {op} ({literal(y)}),{literal(rounded(val))},{len(lines)});')
    lines.append(f'eq(Number(String({literal(x)})),{literal(x)},{len(lines)});')

references = []
for i in range(256):
    n = rng.randrange(-limit, limit)
    x = mp.mpf(n)/unit
    z = rng.randrange(1, 8*unit)
    y = mp.mpf(z)/unit
    for func, args, expected in [
        ('sin', [n], mp.sin(x)), ('cos', [n], mp.cos(x)),
        ('atan', [z], mp.atan(y)), ('sqrt', [abs(n)], mp.sqrt(abs(x))),
        ('log', [z], mp.log(y)), ('exp', [z], mp.exp(y)),
        ('pow', [z, 98304], mp.power(y, mp.mpf('1.5'))),
    ]:
        lines.append(f'print(Math.{func}({",".join(map(literal,args))}).toFixed(16));')
        references.append((func, rounded(expected)))

with TemporaryDirectory() as directory:
    script = Path(directory) / 'check.js'
    script.write_text('\n'.join(lines))
    output = subprocess.check_output([sys.argv[1], str(script)], text=True).splitlines()
assert len(output) == len(references)
errors = {}
for actual, (func, expected) in zip(output, references):
    errors[func] = max(errors.get(func, 0), abs(rounded(mp.mpf(actual))-expected))
print('6000 arithmetic and round-trip checks passed. Maximum sampled raw-step errors:', errors)
assert max(errors.values()) <= 1
