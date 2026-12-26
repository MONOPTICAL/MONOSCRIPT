"""Exercise MONOSAFE through the same CLI as an end user."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
ms = str(Path(sys.argv[1]).resolve())


def check(name, expected, *flags, status=0):
    cmd = [ms, "--verify", *flags, str(name if isinstance(name, Path) else here / (name + ".ms"))]
    result = subprocess.run(cmd, capture_output=True, text=True, timeout=30)
    if result.returncode != status or expected not in result.stderr:
        raise AssertionError((cmd, result.returncode, result.stdout, result.stderr))
    return result.stderr


help_text = subprocess.check_output([ms, "--help"], text=True)
assert "--verify-strict" in help_text and "MONOSAFE" in help_text
for name, count in {
    "proven": 4, "casts": 2, "logic": 4, "divide": 5, "panic": 0, "unknown": 1,
    "callback": 1, "filter": 6,
    "method_valid": 3, "array": 2, "memory": 3, "array_ops": 9, "capacity": 5, "compare": 1,
    "heap": 2, "skip": 1, "while_empty": 0, "adjacent": 4, "substring": 5, "modular": 2, "socket": 12, "method_nested": 2, "leaked_address": 4, "invariants": 10, "tasks": 3, "asserts": 10, "range_append": 10, "partial_condition": 39, "fields": 34, "array_types": 7,
}.items():
    check(name, f"{count} proven, 0 possible violations, 0 unknown", "--verify-strict")

check(here.parent.parent / "examples/06-network/client.ms", "60 proven, 0 possible violations, 0 unknown", "--verify-strict")
check(here / "arrays.ms", " proven, 0 possible violations, 0 unknown", "--verify-strict")
# Быстрая сортировка std и модуль с тестом на нарушенный requires
for path in ("examples/01-words/main.ms", "examples/09-modules-tests/money.ms"):
    check(here.parent.parent / path, " proven, 0 possible violations, 0 unknown", "--verify-strict")
# strlen, gmtime_r и qsort вместе с функцией сравнения, которую он зовёт
check(here.parent.parent / "examples/07-ffi/main.ms", "7 proven, 0 possible violations, 0 unknown", "--verify-strict")
# Обход array<string>, пока std дописывает байты в свой array<u8>
check(here.parent.parent / "examples/06-network/main.ms", "54 proven, 0 possible violations, 0 unknown", "--verify-strict")
check(here.parent / "http_client.ms", "108 proven, 0 possible violations, 0 unknown", "--verify-strict")
for target in ("linux", "windows"):
    check("http_server", "112 proven, 0 possible violations, 0 unknown", "--verify-strict", "--target", target)

# Сам json и большая программа поверх него проходят strict целиком, вместе с тем, что берут из std
for path in ("mono/std/json.ms", "tests/frontend/examples/stack_vm.ms"):
    check(here.parent.parent / path, " proven, 0 possible violations, 0 unknown", "--verify-strict")

# Разбор и запись чисел, журнал, часы, текст и двоичные данные
for path in ("mono/std/core/parse.ms", "mono/std/fmt.ms", "mono/std/log.ms", "tests/monosafe/clock.ms",
             "mono/std/core/bytes.ms", "mono/std/text/utf8.ms", "mono/std/text/unicode.ms", "mono/std/encoding.ms",
             "mono/std/csv.ms", "mono/std/random.ms"):
    check(here.parent.parent / path, " proven, 0 possible violations, 0 unknown", "--verify-strict")

# И сами строки std, и программа со StringBuilder
check(here.parent.parent / "mono/std/core/strings.ms", " proven, 0 possible violations, 0 unknown", "--verify-strict")
check("strings", "50 proven, 0 possible violations, 0 unknown", "--verify-strict")

for name, message in {
    "callback_violation": "requires in positive",
    "method_uncaught": "requires in take", "post": "ensures in bad", "minimum": "requires in divide",
    "violation": "requires in divide", "runtime": "requires in read",
    "loop": "requires in positive", "while": "requires in positive",
    "while_mutation": "requires in positive",
}.items():
    diagnostic = check(name, "Contract violation: " + message, "run", status=1)
    assert "-->" in diagnostic and "Contract at " in diagnostic and "Runtime Error" not in diagnostic

# Число проверок не ограничено ни на программу, ни на функцию: нарушение после сотен доказанных мест всё равно находится.
divide = "[i32]div(i32: a, i32: b)\n|   requires b != 0\n|   return a / b\n"
broken = "|   i32 z = 0\n|   return div(1, z)\n"
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "many.ms"
    for name, source in (
        ("many functions", divide + "".join(f"[i32]g{k}(i32: x, i32: y)\n|   requires y > {k}\n|   return div(x, y)\n" for k in range(600)) + "[i32]main()\n" + broken),
        ("one function", divide + "[i32]main()\n|   i32 t = 0\n" + "".join(f"|   t = div({k}, {k + 1})\n" for k in range(600)) + broken),
    ):
        path.write_text(source, encoding="utf-8")
        result = subprocess.run([ms, "--verify", str(path)], capture_output=True, text=True, timeout=60)
        assert result.returncode == 1 and "Contract violation: requires in div" in result.stderr, (name, result.stderr[-500:])
    # Решатель тонет в a * b != c и не знает, дойдёт ли программа до div. Заведомо ложное условие всё равно видно
    path.write_text("[i64]need(i64: a, i64: b, i64: c)\n|   requires a * b != c\n|   return a\n" + divide +
        "[i32]f(i64: x, i64: y)\n|   requires x > 1 and y > 1 and x < 4000000000 and y < 4000000000\n|   i64 t = need(x, y, 1000000016000000063)\n" +
        broken + "[i32]main()\n|   return f(2, 3)\n", encoding="utf-8")
    result = subprocess.run([ms, "--verify", str(path)], capture_output=True, text=True, timeout=60)
    assert "iolation of requires in div" in result.stderr or "Contract violation: requires in div" in result.stderr, result.stderr

caught = check("method_caught", "Caught contract panic: requires in take", "--verify-strict", "--verbose", "test")
assert "0 possible violations, 0 unknown" in caught and "Proven: ensures in take" in caught
check("callback_unknown", "Unresolved: indirect call", "--verify-strict", status=1)
check("callback_mixed", "Possible violation of requires in positive", "--verify-strict", status=1)
check("filter_double", "Possible violation of push bounds", "--verify-strict", status=1)
check("method_dynamic", "Possible violation of requires in take", "--verify-strict", status=1)

# Every link of a chain is checked, not only the first one.
nested = (here / "method_nested.ms").read_text(encoding="utf-8")
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "nested.ms"
    for good, bad, expected in (
        ("box.take(1)", "box.take(0)", "Contract violation: requires in take"),
        ("same().take(2)", "same().take(-2)", "Contract violation: requires in take"),
        ("o.holder.box.take(1)", "echo(cstr(o.holder.box.items[5]))", "Safety violation: index bounds"),
    ):
        assert good in nested
        path.write_text(nested.replace(good, bad), encoding="utf-8")
        result = subprocess.run([ms, "--verify-strict", str(path)], capture_output=True, text=True, timeout=30)
        assert result.returncode == 1 and expected in result.stderr, (bad, result.stdout, result.stderr)

# Two arrays of one type may be the same array, also when a namespace shortens the name of the type. Every program crashes.
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "same.ms"
    shop = "[namespace]shop\n|   [struct]Item\n|   |   i32 price = 0\n|   [struct]Cart\n|   |   array<Item> items = []\n"
    for name, text in {
        "parameters": "[i32]f(array<i32>: a, array<i32>: b)\n|   if len(a) != 1 or len(b) == 0: return 0\n|   pop(b)\n"
                      "|   return a[0]\n[i32]main()\n|   array<i32> x = [1]\n|   return f(x, x)\n",
        "field": shop + "[i32]f(shop.Cart: c, array<shop.Item>: b)\n|   if len(c.items) != 1 or len(b) == 0: return 0\n|   pop(b)\n"
                 "|   return c.items[0].price\n[i32]main()\n|   shop.Cart c = shop.Cart()\n|   push(c.items, shop.Item())\n|   return f(c, c.items)\n",
        "inside namespace": shop + "|   [i32]f(Cart: c, array<Item>: b)\n|   |   if len(c.items) != 1 or len(b) == 0: return 0\n|   |   pop(b)\n"
                 "|   |   return c.items[0].price\n[i32]main()\n|   shop.Cart c = shop.Cart()\n|   push(c.items, shop.Item())\n|   return shop.f(c, c.items)\n",
    }.items():
        path.write_text(text, encoding="utf-8")
        log = subprocess.run([ms, "--verify", "--verbose", str(path)], capture_output=True, text=True, timeout=30).stderr
        assert "Unresolved: index bounds for" in log and "Proven: index bounds" not in log, (name, log)
        crash = subprocess.run([ms, "run", str(path)], capture_output=True, text=True, timeout=30)
        assert crash.returncode == 101 and "out of bounds" in crash.stdout + crash.stderr, (name, crash)

# The understood half of a condition must not prove more than it says.
partial = (here / "partial_condition.ms").read_text(encoding="utf-8")
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "partial.ms"
    for old, new in (
        ("len(parts) != 2 or", "len(parts) != 2 and"),
        ("len(parts) != 2 or", "len(parts) == 2 or"),
        ('startsWith(text, "1") and', 'startsWith(text, "1") or'),
        ("if !(len(parts) == 2 and", "if !(len(parts) == 2 or"),
        ("i < len(words) and", "i <= len(words) and"),
        ("i < len(words) and", "i < len(words) or"),  # reads words[i] exactly when i is out of range
    ):
        assert partial.count(old) == 1, old
        path.write_text(partial.replace(old, new), encoding="utf-8")
        result = subprocess.run([ms, "--verify-strict", str(path)], capture_output=True, text=True, timeout=30)
        assert result.returncode == 1 and "violation" in result.stderr and "index bounds for" in result.stderr, (new, result.stderr)

# Counting appends: each change makes a contract of range_append.ms false or impossible to know.
counted = (here / "range_append.ms").read_text(encoding="utf-8")
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "counted.ms"
    square = "|   |   push(out, i * i)\n"
    for name, old, new in (
        ("skip", square, "|   |   if i == 1: continue\n" + square),
        ("stop", square, "|   |   if i == 1: break\n" + square),
        ("hidden skip", square, "|   |   i32 k = maybe(i)? else: continue\n" + square),
        ("sometimes", square, "|   |   if i > 1: push(out, i)\n"),
        ("twice", square, square * 2),
        ("shorter", "for i in range(n)\n" + square, "for i in range(1, n)\n" + square),
        ("counter moved", square, square + "|   |   i += 1\n"),
        ("counter back", square, square + "|   |   if i == 1 and len(seen) == 0\n|   |   |   push(seen, 1)\n|   |   |   i -= 2\n"),
        ("grown elsewhere", square, square + "|   |   grow(out)\n"),
        ("grown through a map", square, square + '|   |   map<string, array<i32>> box = {"x": out}\n|   |   growAll(box)\n'),
        ("not empty", "|   array<i32> out = []\n|   for i in range(n)\n" + square, "|   array<i32> out = [7]\n|   for i in range(n)\n" + square),
        ("grown before", "|   for i in range(n)\n" + square, "|   push(out, 7)\n|   for i in range(n)\n" + square),
        ("one branch", "|   |   else: push(out, -i)\n", ""),
        ("negative length", "|   requires n >= 0\n|   ensures len(result) == n\n", "|   ensures len(result) == n\n"),
    ):
        assert counted.count(old) == 1, name
        text = counted.replace(old, new).replace("[array<i32>]squares(i32: n)\n", """[result<i32>]maybe(i32: i)
|   if i == 1: return err("one")
|   return ok(i)

[void]grow(array<i32>: a)
|   push(a, 0)

[void]growAll(map<string, array<i32>>: all)
|   push(all["x"], 0)

[array<i32>]squares(i32: n)
""")
        if name == "counter back":
            text = text.replace("|   array<i32> out = []\n|   for i in range(n)\n" + square,
                                "|   array<i32> seen = []\n|   array<i32> out = []\n|   for i in range(n)\n" + square)
        path.write_text(text, encoding="utf-8")
        log = subprocess.run([ms, "--verify", "--verbose", str(path)], capture_output=True, text=True, timeout=30)
        function = "between" if name == "one branch" else "squares"
        assert log.returncode in (0, 1) and f" ensures in {function}" in log.stderr, (name, log.stderr)
        assert f"Proven: ensures in {function}" not in log.stderr, (name, log.stderr)
        call = "len(squares(-1))" if name == "negative length" else "len(squares(3)) + len(between(2, 5))"
        path.write_text(text.split("[i32]main()")[0] + f"[i32]main()\n|   return {call}\n", encoding="utf-8")
        crash = subprocess.run([ms, "run", str(path)], capture_output=True, text=True, timeout=30)
        assert crash.returncode == 101 and "ensures failed" in crash.stdout + crash.stderr, (name, crash)

    # The body may move the counter below the start of the range.
    path.write_text("""[i32]main()
|   array<i32> a = [1, 2, 3, 4, 5]
|   for i in range(0, 5)
|   |   echo(cstr(a[i]))
|   |   i -= 3
|   return 0
""", encoding="utf-8")
    log = subprocess.run([ms, "--verify", "--verbose", str(path)], capture_output=True, text=True, timeout=30).stderr
    assert "Possible violation of index bounds for a" in log, log

# A checked field may be changed through another name. Each program really reads out of bounds, and the finding must
# be on the very line that crashes.
head = """[struct]Box
|   i32 at = 0
[struct]R
|   string source = "abc"
|   i32 pos = 0
|   array<i32> items = [1, 2]
|   Box box = Box()
|   [void]reset()
|   |   self.pos = 9
[void]move(R: r)
|   r.pos = 9
[void]deep(R: r)
|   move(r)
[i1]moved(R: r)
|   r.pos = 9
|   return true
R shared = R()
[void]moveShared()
|   shared.pos = 9
i32 level = 0
[i1]raise(i32: x)
|   level = 9
|   return true
[i1]indirect(func: f() -> i1)
|   return f()
[i32]body(R: r, R: q, array<R>: all)
"""
valid = "|   if r.pos < 0 or r.pos >= len(r.source): return 0\n"
use = "|   return r.source[r.pos]->i32\n"
cases = {
    "direct": valid + "|   r.pos = 9\n" + use,
    "alias": valid + "|   q.pos = 9\n" + use,
    "alias source": valid + "|   q.source = \"\"\n" + use,
    "alias local": "|   R z = r\n" + valid + "|   z.pos = 9\n" + use,
    "function": valid + "|   move(r)\n" + use,
    "function twice removed": valid + "|   deep(r)\n" + use,
    "through alias": valid + "|   move(q)\n" + use,
    "method": valid + "|   r.reset()\n" + use,
    "method of alias": valid + "|   q.reset()\n" + use,
    "global": valid + "|   moveShared()\n" + use,
    "array element": valid + "|   all[0].pos = 9\n" + use,
    "reassigned object": valid + "|   R n = R()\n|   n.pos = 9\n|   r = n\n" + use,
    "reassigned in branch": valid + "|   if len(all) > 0\n|   |   R n = R()\n|   |   n.pos = 9\n|   |   r = n\n" + use,
    "reassigned in loop": valid + "|   R n = R()\n|   n.pos = 9\n|   i32 s = 0\n|   for i in range(2)\n|   |   s += r.source[r.pos]->i32\n|   |   r = n\n|   return s\n",
    "changed in loop": valid + "|   i32 s = 0\n|   for i in range(2)\n|   |   s += r.source[r.pos]->i32\n|   |   q.pos = 9\n|   return s\n",
    "called in loop": valid + "|   i32 s = 0\n|   for i in range(2)\n|   |   s += r.source[r.pos]->i32\n|   |   move(q)\n|   return s\n",
    "nested object": "|   if r.box.at < 0 or r.box.at >= len(r.source): return 0\n|   Box n = Box()\n|   n.at = 9\n|   q.box = n\n|   return r.source[r.box.at]->i32\n",
    "nested field": "|   if r.box.at < 0 or r.box.at >= len(r.source): return 0\n|   Box n = r.box\n|   n.at = 9\n|   return r.source[r.box.at]->i32\n",
    "field array shrinks": "|   if len(r.items) != 2: return 0\n|   array<i32> z = r.items\n|   pop(z)\n|   pop(z)\n|   return r.items[1]\n",
    "field array replaced": "|   if len(r.items) != 2: return 0\n|   q.items = [1]\n|   return r.items[1]\n",
    "lambda": valid + "|   i1 z = indirect([i1]() -> moved(r))\n" + use,
    "inside condition": valid + "|   if moved(q) and r.source[r.pos] == 'a': return 1\n|   return 0\n",
    "inside index": valid + "|   if r.source[r.pos] == 'a' and moved(q): return r.source[r.pos]->i32\n|   return 0\n",
    "plus one": valid + "|   r.pos = r.pos + 3\n" + use,
    "plus assign": valid + "|   r.pos += 3\n" + use,
    "no lower bound": "|   r.pos = 0 - 1\n|   if r.pos >= len(r.source): return 0\n" + use,
    "foreach object": valid + "|   for n in all\n|   |   n.pos = 9\n" + use,
    "else branch": valid + "|   if r.source[r.pos] == 'z': r.pos = 0\n|   else: q.pos = 9\n" + use,
    "attempt": valid + "|   attempt\n|   |   move(q)\n|   panic e\n|   |   echo(\"x\")\n" + use,
    "lambda in loop": valid + "|   i32 s = 0\n|   for i in range(2)\n|   |   s += r.source[r.pos]->i32\n|   |   i1 z = indirect([i1]() -> moved(r))\n|   return s\n",
    "lambda variable": "|   func<i1> g = [i1]() -> moved(r)\n" + valid + "|   i1 z = g()\n" + use,
    "global by callback": "|   shared.pos = 0\n|   level = 0\n|   if len(r.source) != 3: return 0\n|   i1 z = indirect([i1]() -> raise(1))\n|   return r.source[level]->i32\n",
    "global by function": "|   level = 0\n|   if len(r.source) != 3: return 0\n|   i1 z = raise(1)\n|   return r.source[level]->i32\n",
    "global in loop": "|   level = 0\n|   if len(r.source) != 3: return 0\n|   i32 s = 0\n|   for i in range(2)\n|   |   s += r.source[level]->i32\n|   |   i1 z = raise(1)\n|   return s\n",
    "finally": valid + "|   attempt\n|   |   echo(\"x\")\n|   finally\n|   |   move(q)\n" + use,
    "nested object kept": "|   if r.box.at < 0 or r.box.at >= len(r.source): return 0\n|   Box n = Box()\n|   n.at = 9\n|   for i in range(2)\n|   |   if i == 1: return r.source[r.box.at]->i32\n|   |   r.box = n\n|   return 0\n",
    "while loop": valid + "|   i32 s = 0\n|   while s >= 0\n|   |   s += r.source[r.pos]->i32\n|   |   r.pos += 1\n|   return s\n",
}


def hole(name, source):
    path = Path(tmp) / (re.sub(r"\W", "_", name) + ".ms")
    path.write_text(source, encoding="utf-8")
    run = lambda *args: subprocess.run([ms, *args, str(path)], capture_output=True, text=True, timeout=30)
    crash, found, strict = run("run"), run("--verify", "--verbose"), run("--verify-strict")
    line = re.search(r"out of bounds.* at line (\d+)", crash.stdout + crash.stderr)
    assert line, (name, crash)
    marked = re.search(r"(?:Unresolved|iolation)[^\n]*index bounds[^\n]*\n[^\n]*:" + line[1] + ":", found.stderr)
    assert marked and strict.returncode == 1, (name, line[0], found.stderr)


# After assert(x) returned, x is true. Here something still goes wrong between the check and the access.
guard_head = """use mono.tests
[i1]cut(array<i32>: a)
|   pop(a)
|   return true
[result<i32>]maybe()
|   return err("no")
[void]both(i1: cond, i32: x)
|   if !cond: panic("bad")
[void]popped(array<i32>: a)
|   pop(a)
|   if len(a) != 0: panic("bad")
[void]shrink(array<i32>: a)
|   if len(a) == 0: panic("bad")
|   pop(a)
[void]nested(array<i32>: a)
|   if len(a) == 0
|   |   if len(a) < 5: return
|   |   panic("bad")
[void]other(array<i32>: a)
|   if len(a) == 0: panic("bad")
|   else: echo("fine")
[result<void>]early(array<i32>: a)
|   if len(a) == 0
|   |   i32 n = maybe()?
|   |   panic("bad")
|   return ok()
[result<void>]earlyMessage(array<i32>: a)
|   if len(a) == 0: panic(cstr(maybe()?))
|   return ok()
[result<void>]earlyCondition(array<i32>: a)
|   if maybe()? == 1 or len(a) == 0: panic("bad")
|   return ok()
[void]inner(array<i32>: a)
|   for i in range(len(a))
|   |   if len(a) == 1: panic("bad")
[void]caught(array<i32>: a)
|   attempt
|   |   if len(a) == 0: panic("bad")
|   panic e
|   |   echo("caught")
[void]twice(array<i32>: a)
|   if cut(a) and len(a) == 9: panic("bad")
|   if len(a) == 9: panic("bad")
[void]wrong(array<i32>: a, i32: n)
|   if n > 5: panic("bad")
|   n = 9
[i32]first(array<i32>: a)
"""
guards = {
    "and cut": ("[7]", "|   assert(len(a) == 1 and cut(a), \"x\")\n|   return a[0]\n"),
    "and pop": ("[7]", "|   assert(len(a) == 1 and pop(a) == 7, \"x\")\n|   return a[0]\n"),
    "eq pop": ("[7]", "|   both(len(a) == 1, pop(a))\n|   return a[0]\n"),
    "cut after": ("[7]", "|   assert_eq(len(a), 1)\n|   pop(a)\n|   return a[0]\n"),
    "wrong number": ("[7]", "|   assert_eq(len(a), 1)\n|   return a[1]\n"),
    "or": ("[]", "|   assert(len(a) == 1 or a[0-0] == 0 or true, \"x\")\n|   return a[0]\n"),
    "weak or": ("[]", "|   i1 z = len(a) == 0\n|   assert(len(a) == 1 or z, \"x\")\n|   return a[0]\n"),
    "late": ("[7]", "|   popped(a)\n|   return a[0]\n"),
    "shrink": ("[7]", "|   shrink(a)\n|   return a[0]\n"),
    "nested": ("[]", "|   nested(a)\n|   return a[0]\n"),
    "early": ("[]", "|   _ ^= early(a)\n|   return a[0]\n"),
    "early message": ("[]", "|   _ ^= earlyMessage(a)\n|   return a[0]\n"),
    "early condition": ("[]", "|   _ ^= earlyCondition(a)\n|   return a[0]\n"),
    "inner": ("[]", "|   inner(a)\n|   return a[0]\n"),
    "caught": ("[]", "|   caught(a)\n|   return a[0]\n"),
    "caught outside": ("[]", "|   attempt\n|   |   assert(len(a) == 1, \"x\")\n|   panic e\n|   |   echo(\"caught\")\n|   return a[0]\n"),
    "in handler": ("[]", "|   attempt\n|   |   assert(len(a) == 1, \"x\")\n|   panic e\n|   |   return a[0]\n|   return 0\n"),
    "twice": ("[7]", "|   twice(a)\n|   return a[0]\n"),
    "reassigned": ("[7]", "|   i32 n = 1\n|   wrong(a, n)\n|   return a[n]\n"),
    "branch": ("[]", "|   if len(a) == 5: assert(len(a) > 0, \"x\")\n|   return a[0]\n"),
    "loop": ("[]", "|   for i in range(len(a))\n|   |   assert(len(a) > 0, \"x\")\n|   return a[0]\n"),
    "in or": ("[]", "|   i1 z = len(a) == 0 or cut(a)\n|   return a[0]\n"),
    "assert panics": ("[]", "|   assert_panics([void]() -> assert(len(a) == 1, \"x\"))\n|   return a[0]\n"),
    "other": ("[]", "|   i32 n = len(a)\n|   assert(n == 0, \"x\")\n|   return a[n]\n"),
}

programs = {f"field {name}": head + body + "[i32]main()\n|   array<R> all = [shared]\n|   return body(shared, shared, all)\n"
            for name, body in cases.items()}
programs |= {f"guard {name}": guard_head + body + f"[i32]main()\n|   array<i32> data = {data}\n|   return first(data)\n"
             for name, (data, body) in guards.items()}
with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(4) as pool:
    list(pool.map(hole, programs, programs.values()))

# Loop invariants are guessed and then proven by induction. Each of these breaks one and really reads out of bounds.
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "loop.ms"
    for name, lines in {
        "steps back": ["i32 i = 0", "while i < len(a)", "|   echo(cstr(a[i]))", "|   i -= 1"],
        "two steps": ["i32 i = len(a)", "while i > 0", "|   echo(cstr(a[i - 1]))", "|   echo(cstr(a[i - 2]))", "|   i -= 2"],
        "steps back on continue": ["i32 i = 0", "while i < len(a)", "|   echo(cstr(a[i]))", "|   if a[i] == 2", "|   |   i -= 4",
                                   "|   |   continue", "|   i += 1"],
        "inner loop moves it": ["i32 i = 0", "i32 k = 0", "while i < len(a)", "|   echo(cstr(a[i]))", "|   while k < 5",
                                "|   |   k += 1", "|   |   i -= 1"],
        "after the loop": ["i32 i = 0", "while i < len(a)", "|   i += 1", "echo(cstr(a[i]))"],
        "after a break": ["i32 i = 0", "while i < len(a)", "|   i += 1", "|   if i == 3: break", "echo(cstr(a[i]))"],
        "wraps around": ["i32 i = 2147483000", "i32 n = 0", "while n < 3", "|   n += 1", "|   i += 1000",
                         "if i < len(a): echo(cstr(a[i]))"],
        "array shrinks": ["i32 i = 0", "while i < len(a)", "|   pop(a)", "|   echo(cstr(a[i]))", "|   i += 1"],
        "limit grows": ["i32 i = 0", "i32 n = 3", "while i < n", "|   echo(cstr(a[i]))", "|   n += 1", "|   i += 1"],
        "element is an index": ["a[1] = 7", "for i in range(3)", "|   echo(cstr(a[a[i]]))"],
    }.items():
        path.write_text("[i32]main()\n|   array<i32> a = [1, 2, 0]\n" + "".join(f"|   {line}\n" for line in lines) +
                        "|   return 0\n", encoding="utf-8")
        log = subprocess.run([ms, "--verify-strict", str(path)], capture_output=True, text=True, timeout=30)
        assert log.returncode == 1 and "index bounds for a" in log.stderr, (name, log.stdout, log.stderr)
        crash = subprocess.run([ms, "run", str(path)], capture_output=True, text=True, timeout=30)
        assert crash.returncode == 101 and "out of bounds" in crash.stdout + crash.stderr, (name, crash)

    # What is known after a loop is approximate, so dead code after it must not stop the build.
    path.write_text("""[i32]main()
|   array<i32> a = [1]
|   i32 i = 1
|   while i < 10
|   |   i *= 2
|   if i == 11: echo(cstr(a[5]))
|   return 0
""", encoding="utf-8")
    log = subprocess.run([ms, "--verify", str(path)], capture_output=True, text=True, timeout=30)
    assert log.returncode == 0 and "Possible violation of index bounds" in log.stderr, log

# Only static analysis for invalid native operations.
for name, message in {
    "oversize": "memcpy", "offset": "memcpy", "overlap": "memcpy",
    "double_free": "free ownership", "freed": "memmove",
    "stale": "index bounds", "copy_invalid": "copyInto bounds",
}.items():
    check(name, "Safety violation: " + message, status=1)

# The kernel trusts the length it is given, so a wrong one is a memory error in the caller.
declarations = (here / "socket.ms").read_text(encoding="utf-8").split("[i32]main()")[0]
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "bad.ms"
    for body, expected in {
        "c.recv(fd, data(bytes), 9->usize, 0)": "Safety violation: recv buffer",
        "c.recv(fd, ptrAdd(data(bytes), 4), 5->usize, 0)": "Safety violation: recv buffer",
        "c.recv(fd, data(bytes), count->usize, 0)": "Possible violation of recv buffer",
        'c.recv(fd, data("constant"), 1->usize, 0)': "Safety violation: recv buffer",
        "c.send(fd, data(bytes), 9->usize, 0)": "Safety violation: send buffer",
        "c.connect(fd, addr(peer), 17)": "Safety violation: connect address",
        "c.accept(fd, addr(peer), addr(large))": "Safety violation: accept address",
        "c.recvfrom(fd, data(bytes), 8->usize, 0, addr(peer), addr(large))": "Safety violation: recvfrom address",
        "c.setsockopt(fd, 1, 2, addr(count), 8)": "Safety violation: setsockopt option",
        # What an address kept in a variable points to may change or die, so it proves nothing.
        "c.accept(fd, addr(peer), kept)": "Unresolved: accept address",
        "c.accept(fd, addr(peer), addr(size)); c.accept(fd, addr(peer), addr(size))": "Unresolved: accept address",
        # A function whose shape does not match the real one is not the real one.
        "c.shutdown(fd)": "Unresolved: unmodeled FFI call",
    }.items():
        lines = "".join(f"|   |   {line}\n" for line in body.split("; "))
        path.write_text(declarations + """[void]run(i32: fd, i32: count)
|   array<u8> bytes = make<u8>(8)
|   NetPeer peer = NetPeer()
|   u32 size = 16
|   u32 large = 17
|   unsafe
|   |   ptr<u32> kept = addr(size)
|   |   size = 16
""" + lines + "[i32]main()\n|   run(3, 4)\n|   return 0\n", encoding="utf-8")
        result = subprocess.run([ms, "--verify-strict", str(path)], capture_output=True, text=True, timeout=30)
        assert result.returncode == 1 and expected in result.stderr, (body, expected, result.stderr)

    # The network modules pass the strict mode as a whole on both systems.
    path.write_text("""use mono.net.tcp, mono.net.udp, mono.net.socket
[i32]main()
|   TcpListener l = tcp.listen("127.0.0.1", 0)? else: return 1
|   TcpStream a = tcp.connect("127.0.0.1", l.localPort()? else 0)? else: return 2
|   TcpStream b = l.accept()? else: return 3
|   array<u8> buffer = make<u8>(4)
|   a.write("ping")? else: return 4
|   b.read(buffer)? else: return 5
|   b.setTimeout(1000)? else: return 9
|   b.write(buffer)? else: return 10
|   echo(sockets.format(a.peer()) + (a.readText()? else ""))
|   a.shutdownWrite()? else: return 11
|   a.close()? else: return 12
|   UdpSocket u = udp.bind("127.0.0.1", 0)? else: return 6
|   u.sendTo("127.0.0.1", u.localPort()? else 0, buffer)? else: return 7
|   u.receive()? else: return 8
|   TcpStream c = tcp.connect("::1", l.localPort()? else 0, 1000)? else: return 13
|   c.atEnd()? else: return 14
|   c.readUntil("\\r\\n", 100)? else: return 15
|   c.readExact(4)? else: return 16
|   echo(c.readLine()? else "")
|   return 0
""", encoding="utf-8")
    for target in ("linux", "windows"):
        result = subprocess.run([ms, "--target", target, "--verify-strict", "--verbose", str(path)],
                                capture_output=True, text=True, timeout=30)
        log = result.stderr
        assert result.returncode == 0 and "0 possible violations, 0 unknown" in log, (target, log)
        for call in ("recv buffer", "send buffer", "accept address", "connect address", "bind address",
                     "sendto buffer", "sendto address", "recvfrom buffer", "recvfrom address", "getsockname address"):
            assert f"Proven: {call}" in log, (target, call, log)
            assert f"Unresolved: {call}" not in log and f"violation of {call}" not in log, (target, call, log)

# A getaddrinfo list is alive after code 0 and until freeaddrinfo. Break the correct walk one line at a time.
walk = (here / "addrinfo.ms").read_text(encoding="utf-8")
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "walk.ms"
    def verdict(text):
        path.write_text(text, encoding="utf-8")
        return subprocess.run([ms, "--target", "linux", "--verify-strict", str(path)],
                              capture_output=True, text=True, timeout=30)
    # drop() frees a pointer it knows nothing about, which is the only thing to report in the correct program.
    clean = walk.replace("[void]drop(ptr<Info>: p)\n|   unsafe\n|   |   c.freeaddrinfo(p)\n", "[void]drop(ptr<Info>: p)\n|   return\n")
    assert clean != walk
    good = verdict(clean)
    assert good.returncode == 0 and "5 proven, 0 possible violations, 0 unknown" in good.stderr, good
    free = "|   |   c.freeaddrinfo(first)\n"
    step = "|   |   |   current = entry.next\n"
    start = "|   |   ptr<Info> current = first\n"
    test = "|   |   if code != 0: return\n"
    for name, old, new, expected in (
        ("code ignored", test, "", "Possible violation of load bounds"),
        ("code inverted", test, "|   |   if code == 0: return\n", "Safety violation: load bounds"),
        ("free twice", free, free * 2, "Safety violation: freeaddrinfo"),
        ("free first", start, start + free, "Safety violation: load bounds"),
        ("free inside the loop", step, step + "|" + free, "Unresolved: load bounds"),
        ("free the middle", free, "|   |   c.freeaddrinfo(current)\n", "Unresolved: freeaddrinfo"),
        ("use after free", free, free + "|   |   Info again = load(first)\n", "Safety violation: load bounds"),
        ("free in one branch", free, free + "|   |   if len(host) > 3: c.freeaddrinfo(first)\n", "Safety violation: freeaddrinfo"),
        ("null not checked", "while !ptrNull(current)", "while true", "Possible violation of load bounds"),
        ("address not checked", "!ptrNull(entry.address) and ", "", "Possible violation of load bounds"),
        ("length not checked", " and entry.length >= 16", "", "Possible violation of load bounds"),
        ("length too small", "entry.length >= 16", "entry.length >= 15", "Possible violation of load bounds"),
        ("freed by a function", start, start + "|   |   drop(first)\n", "Unresolved: load bounds"),
        ("next freed by a function", step, step + "|   |   |   drop(entry.next)\n", "Unresolved: load bounds"),
        ("kept in a field", start, start + "|   |   Keeper k = Keeper()\n|   |   k.p = first\n", "Unresolved: load bounds"),
        ("node replaced", start, start + "|   |   ptr<ptr<Info>> hole = addr(current)\n", "Unresolved: load bounds"),
        ("next rewritten", step, "|   |   |   entry.next = addr(hints)\n" + step, "Unresolved: load bounds"),
        ("not from the list", step, step + "|   |   |   current = addr(hints)\n", "Unresolved: load bounds"),
        ("second query", free, "|   |   c.getaddrinfo(host, \"81\", addr(hints), addr(first))\n" + free, "Unresolved: load bounds"),
        ("wrong layout", "|   ptr<NetPeer> address\n|   ptr<void> canonical\n",
         "|   ptr<void> canonical\n|   ptr<NetPeer> address\n", "Unresolved: load bounds"),
        ("unknown hints", "addr(hints)", "same(addr(hints))", "Unresolved: getaddrinfo hints"),
    ):
        assert clean.count(old) == 1, name
        result = verdict(clean.replace(old, new))
        assert result.returncode == 1 and expected in result.stderr, (name, result.stdout, result.stderr)

# A kept address changes the variable behind the back of its assignments: a[i] really fails in all of these.
helpers = """[struct]Keeper
|   ptr<i32> p = null

[void]poke(ptr<i32>: p)
|   unsafe
|   |   store(p, 100)

[ptr<i32>]same(ptr<i32>: p)
|   return p

"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "leak.ms"
    for name, lines in {
        "variable": ["ptr<i32> p = addr(i)", "i = 1", "store(p, 100)", "echo(cstr(a[i]))"],
        "guard": ["ptr<i32> p = addr(i)", "i = 1", "if i >= 0 and i < 2", "|   store(p, 100)", "|   echo(cstr(a[i]))"],
        "function": ["i = 1", "poke(addr(i))", "echo(cstr(a[i]))"],
        "returned": ["ptr<i32> p = same(addr(i))", "i = 1", "store(p, 100)", "echo(cstr(a[i]))"],
        "ptrAdd": ["ptr<i32> p = ptrAdd(addr(i), 0)", "i = 1", "store(p, 100)", "echo(cstr(a[i]))"],
        "field": ["Keeper k = Keeper()", "k.p = addr(i)", "i = 1", "store(k.p, 100)", "echo(cstr(a[i]))"],
        "array": ["array<ptr<i32>> all = [addr(i)]", "i = 1", "store(all[0], 100)", "echo(cstr(a[i]))"],
        "map": ['map<string, ptr<i32>> all = {"x": addr(i)}', "i = 1", 'store(all["x"], 100)', "echo(cstr(a[i]))"],
        "loop": ["ptr<i32> p = null", "while true", "|   i = 1", "|   if !ptrNull(p): store(p, 100)",
                 "|   echo(cstr(a[i]))", "|   p = addr(i)"],
        "counter": ["for k in range(0, 2)", "|   ptr<i32> p = addr(k)", "|   store(p, 100)", "|   echo(cstr(a[k]))"],
        "parameter": ["ptr<i32> p = addr(n)", "n = 1", "store(p, 100)", "echo(cstr(a[n]))"],
    }.items():
        path.write_text(helpers + "[void]run(i32: n)\n|   array<i32> a = [1, 2]\n|   i32 i = 0\n|   unsafe\n" +
                        "".join(f"|   |   {line}\n" for line in lines) + "[i32]main()\n|   run(0)\n|   return 0\n",
                        encoding="utf-8")
        log = subprocess.run([ms, "--verify", "--verbose", str(path)], capture_output=True, text=True, timeout=30)
        assert log.returncode == 0 and "Unresolved: index bounds for a" in log.stderr, (name, log.stdout, log.stderr)
        assert "Proven: index bounds for a\n" not in log.stderr, (name, log.stderr)
        crash = subprocess.run([ms, "run", str(path)], capture_output=True, text=True, timeout=30)
        assert crash.returncode == 101 and "index 100 out of bounds" in crash.stdout + crash.stderr, (name, crash)

check("overflow", "x=2147483647")
check("loop_effect", "Possible violation of index bounds")
check("overflow", "error: Possible violation", "--verify-strict", status=1)
check("dynamic", "1 possible violation")
check("dynamic", "error: Possible violation of requires in read", "--verify-strict", status=1)
check("dynamic", "Runtime Error: requires failed in read", "run", status=101)
check("substring", "Proven: copyInto bounds", "--verbose", "run")
check("memory", "Proven: memcpy", "--verbose", "run")
jit = check("memory", "data dependencies", "--verbose", "--timings", "run")
with tempfile.TemporaryDirectory() as tmp:
    output = Path(tmp) / ("checked.exe" if sys.platform == "win32" else "checked")
    aot = check("unsigned", "2 proven", "--timings", "--compile", str(output))
    subprocess.run([output], check=True, timeout=10)
    for log in (jit, aot):
        assert log.index("building control-flow graphs") < log.index("reachability and data flow")
        assert log.index("reachability and data flow") < log.index("Z3 contracts") < log.index("building LLVM IR")
