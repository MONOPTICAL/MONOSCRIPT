#!/usr/bin/env python3
"""Every integer type cast to every other one, in every place where the result can go, against the same arithmetic in Python.

    python3 tests/casts.py ./ms [jit|compile|all]
"""
import collections
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys
import tempfile

BITS = {'i8': 8, 'i16': 16, 'i32': 32, 'i64': 64, 'u8': 8, 'u16': 16, 'u32': 32, 'u64': 64}


def cast(value, t):
    if t == 'i1': return int(value != 0)
    if t in ('float', 'f64'): return float(value)
    value = int(value) & ((1 << BITS[t]) - 1)
    return value - (1 << BITS[t]) if t[0] == 'i' and value >> (BITS[t] - 1) else value


def show(value, t):
    return ('false', 'true')[value] if t == 'i1' else str(value)


def edge(t):
    """The value that shows a lost cast best: all bits set."""
    return -1 if t[0] == 'i' else (1 << BITS[t]) - 1


def number(value):
    # An unsigned literal is at most the i64 maximum
    return str(value) if value < 1 << 63 else f'bnot {(1 << 64) - 1 - value}->u64'


def sources(s):
    return {
        'array': (f'|   array<{s}> a = [v]', 'a[0]'),
        'field': (f'|   S_{s} o = S_{s}()\n|   o.f = v', 'o.f'),
        'call': ('', f'id_{s}(v)'),
        'method': (f'|   S_{s} o = S_{s}()\n|   o.f = v', 'o.get()'),
        'sum': (f'|   {s} zero = 0', '(v + zero)'),
        'negated': (f'|   {s} w = -v', '(-w)') if s[0] == 'i' else (f'|   {s} w = bnot v', '(bnot w)'),
        'unwrapped': ('', f'wrap_{s}(v)?'),
        'param': ('', 'v'),
    }


def cases():
    """(name, setup, expression that gives a string, expected text)"""
    for s in BITS:
        table = sources(s)
        for name, (setup, src) in table.items():
            for t in [*BITS, 'i1']:
                once = cast(edge(s), t)
                text = show(once, t)
                c = f'{src}->{t}'
                yield f'{s}->{t} {name} join', s, setup, f'"" + ({c})', text
                yield f'{s}->{t} {name} join left', s, setup, f'({c}) + ""', text
                yield f'{s}->{t} {name} cstr', s, setup, f'cstr({c})', text
                yield f'{s}->{t} {name} assign', s, setup + f'\n|   {t} r = {c}', 'cstr(r)', text
                yield f'{s}->{t} {name} generic', s, setup, f'text({c})', text
                yield f'{s}->{t} {name} argument', s, setup, f'show_{t}({c})', text
                yield f'{s}->{t} {name} equal', s, setup + f'\n|   {t} r = {number(once) if t != "i1" else text}', f'cstr(({c}) == r)', 'true'
                for u in [*BITS, 'f64']:  # and one more cast
                    if u == 'f64' and (abs(once) >= 1 << 53 or t == 'i1'): continue
                    yield f'{s}->{t}->{u} {name} twice', s, setup, f'cstr(({c})->{u})', show(cast(once, u), u)
                    yield f'{s}->{t}->{u} {name} twice assign', s, setup + f'\n|   {u} r = ({c})->{u}', 'cstr(r)', show(cast(once, u), u)
                if t == 'i1': continue
                yield f'{s}->{t} {name} element', s, setup + f'\n|   array<{t}> r = [{c}]', 'cstr(r[0])', text
                yield f'{s}->{t} {name} add', s, setup + f'\n|   {t} one = 1', f'cstr(({c}) / one)', text
                yield f'{s}->{t} {name} add literal', s, setup, f'cstr(({c}) / 1)', text
                yield f'{s}->{t} {name} less', s, setup, f'cstr(({c}) < 0)', show(int(once < 0), 'i1')
                if t[0] == 'i' and t != 'i64':
                    yield f'{s}->{t} {name} wider operand', s, setup + '\n|   i64 big = 0', f'cstr(({c}) + big)', text
                if t[0] == 'u' and t != 'u64':
                    yield f'{s}->{t} {name} wider operand', s, setup + '\n|   u64 big = 0', f'cstr(({c}) + big)', text
                    yield f'{s}->{t} {name} widened', s, setup + f'\n|   u64 r = {c}', 'cstr(r)', text
                if t not in ('i64', 'u64'):
                    yield f'{s}->{t} {name} with f64', s, setup + '\n|   f64 zero_f = 0.0', f'cstr(({c}) + zero_f)', str(float(once))
    for literal in (300, -1, 70000, 5000000000):
        for t in [*BITS, 'i1']:
            once = cast(literal, t)
            c = f'({literal})->{t}' if literal < 0 else f'{literal}->{t}'
            yield f'literal {c} join', 'i32', '', f'"" + ({c})', show(once, t)
            yield f'literal {c} cstr', 'i32', '', f'cstr({c})', show(once, t)
            yield f'literal {c} assign', 'i32', f'|   {t} r = {c}', 'cstr(r)', show(once, t)
            yield f'literal {c} generic', 'i32', '', f'text({c})', show(once, t)
            for u in BITS:
                yield f'literal {c}->{u} twice', 'i32', '', f'cstr(({c})->{u})', show(cast(once, u), u)
    for value in (-1.5, 200.75):
        for t in BITS:
            if cast(int(value), t) != int(value): continue  # panics by design
            for u in BITS:
                yield f'float {value}->{t}->{u}', 'i32', f'|   f64 x = {value}', f'cstr((x->{t})->{u})', show(cast(int(value), u), u)
            yield f'float {value}->{t} join', 'i32', f'|   f64 x = {value}', f'"" + (x->{t})', str(int(value))


    for literal, t, want in (('7.9', 'i32', '7'), ('-7.9', 'i8', '-7'), ('0.5', 'i1', 'false'), ('1.5', 'float', '1.5'), ('5', 'f64', '5.0'),
                             ('5', 'float', '5.0'), ('true', 'i32', '1'), ('true', 'u8', '1'), ('true', 'f64', '1.0'), ('0', 'i1', 'false'),
                             ("'a'", 'i32', '97'), ("'a'", 'u8', '97'), ("'a'", 'i64', '97'), ('98', 'char', 'b'), ('354', 'char', 'b')):
        c = f'({literal})->{t}'
        yield f'literal {c} join', 'i32', '', f'"" + ({c})', want
        yield f'literal {c} cstr', 'i32', '', f'cstr({c})', want
        yield f'literal {c} generic', 'i32', '', f'text({c})', want
        yield f'literal {c} assign', 'i32', f'|   {t} r = {c}', 'cstr(r)', want
        if t not in ('i1', 'float', 'f64'): yield f'literal {c} twice', 'i32', '', f'cstr(({c})->i64)', want if t != 'char' else '98'
    for byte in (97, 200):  # a char is a byte without a sign
        for t in [*BITS, 'i1']:
            yield f'char {byte}->{t}', 'i32', f'|   char x = {byte}->char', f'cstr(x->{t})', show(cast(byte, t), t)
            yield f'char {byte}->{t}->i64', 'i32', f'|   char x = {byte}->char', f'cstr((x->{t})->i64)', str(cast(byte, t))


HEAD = '[string]text<T>(T: x)\n|   return "" + x\n\n' + ''.join(
    f'[string]show_{t}({t}: x)\n|   return cstr(x)\n\n' for t in [*BITS, 'i1']) + ''.join(
    f'[{s}]id_{s}({s}: x)\n|   return x\n\n[result<{s}>]wrap_{s}({s}: x)\n|   return ok(x)\n\n'
    f'[struct]S_{s}\n|   {s} f = 0\n|   [{s}]get()\n|   |   return self.f\n\n' for s in BITS)


def program(group):
    out = [HEAD]
    for i, (_, s, setup, expression, _) in enumerate(group):
        body = '\n'.join(line for line in setup.split('\n') if line)
        out.append(f'[result<string>]c{i}({s}: v)\n' + (body + '\n' if body else '') + f'|   return ok({expression})\n')
    out.append('[i32]main()')
    for s in BITS: out.append(f'|   {s} v_{s} = {number(edge(s))}')
    for i, case in enumerate(group): out.append(f'|   echo(c{i}(v_{case[1]})? else "error")')
    return '\n'.join(out) + '\n|   return 0\n'


def run(ms, mode, group, folder, index):
    """[(name, got, expected)] of the cases that failed. A program that does not compile is split to find the case."""
    path = Path(folder) / f'{mode}{index}.ms'
    path.write_text(program(group), encoding='utf-8')
    if mode == 'jit': command = [ms, 'run', path]
    else:
        built = subprocess.run([ms, '--compile', path.with_suffix('.exe'), path], capture_output=True, text=True, timeout=300)
        command = [path.with_suffix('.exe')] if built.returncode == 0 else [ms, 'check', path]
    done = subprocess.run(command, capture_output=True, text=True, timeout=300)
    lines = [line for line in done.stdout.splitlines() if not line.startswith('[main exited')]
    if done.returncode == 0 and len(lines) == len(group):
        return [(c[0], got, c[4]) for c, got in zip(group, lines) if got != c[4]]
    if len(group) == 1:
        return [(group[0][0], 'REJECT ' + (done.stderr.splitlines() or [str(done.returncode)])[0], group[0][4])]
    half = len(group) // 2
    return run(ms, mode, group[:half], folder, f'{index}a') + run(ms, mode, group[half:], folder, f'{index}b')


def main():
    ms = str(Path(sys.argv[1]).resolve())
    modes = ('jit', 'compile') if len(sys.argv) < 3 or sys.argv[2] == 'all' else (sys.argv[2],)
    everything = list(cases())
    groups = [everything[i:i + 400] for i in range(0, len(everything), 400)]
    bad = 0
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder, ThreadPoolExecutor(4) as pool:
        for mode in modes:
            failed = [f for part in pool.map(lambda g: run(ms, mode, g[1], folder, g[0]), enumerate(groups)) for f in part]
            bad += len(failed)
            print(f'{mode}: {len(everything) - len(failed)} of {len(everything)}')
            kinds = collections.defaultdict(list)
            for name, got, want in failed: kinds[' '.join(name.split(' ')[1:]) + (' REJECT' if got.startswith('REJECT') else '')].append((name, got, want))
            for kind, items in sorted(kinds.items()):
                print(f'  {kind}: {len(items)}, ' + '; '.join(f'{n}: {g}, not {w}' for n, g, w in items[:2])[:260])
    return bad != 0


if __name__ == '__main__':
    sys.exit(main())
