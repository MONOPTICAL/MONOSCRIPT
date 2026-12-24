#!/usr/bin/env python3
"""Собирает плагин на C через ms plugin build и зовёт его из .ms в трёх режимах: O2, без O2, --compile.

Запуск: python3 tests/plugins.py ./ms
Нужны zig (или ZIG=/путь) и ms, собранный с Wasmtime. Без zig тест пропускается (код 77).
"""
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

compiler = str(pathlib.Path(sys.argv[1]).resolve())
if not shutil.which(os.environ.get("ZIG") or "zig"):
    print("skipped: zig not found")
    sys.exit(77)


def run(*args):
    return subprocess.run([str(a) for a in args], capture_output=True, text=True, timeout=60, cwd=root)


NUMBERS = {
    "i8": ("int8_t", "-128"), "u8": ("uint8_t", "255"), "i16": ("int16_t", "-32768"), "u16": ("uint16_t", "65535"),
    "i32": ("int32_t", "-2147483648"), "u32": ("uint32_t", "4294967295"), "i64": ("int64_t", "-9007199254740993"),
    "u64": ("uint64_t", "9223372036854775807"), "float": ("float", "-1.5"), "f64": ("double", "0.1"),
}

declaration = """[extern]t("t.wasm")
|   [result<string>]join(string: a, i8: n, string: b, f64: x, array<u8>: data)
|   [result<string>]zero()
|   [result<i32>]code(i32: value)
|   [result<i32>]forever()
|   [result<i32>]count()
|   [result<i32>]size(array<u8>: data)
|   [result<i32>]unused()
|   [result<i32>]recurse(i32: n)
|   [result<array<u8>>]fill(i32: n)
"""
code = """#include "t_plugin.h"
#include <stdio.h>
#include <string.h>
int32_t t_join(const char* a, int8_t n, const char* b, double x, const uint8_t* data, uint32_t data_len, char* out, uint32_t out_cap, uint32_t* out_len) {
    *out_len = (uint32_t)snprintf(out, out_cap, "%s|%d|%s|%g|%u", a, n, b, x, data_len);
    return 0;
}
int32_t t_zero(char* out, uint32_t out_cap, uint32_t* out_len) { memcpy(out, "a\\0b", 3); *out_len = 3; return 0; }
int32_t t_code(int32_t value, int32_t* out) { *out = 0; return value; }
int32_t t_forever(int32_t* out) { for (volatile int i = 0;; i++) *out = i; }
static int calls; // память каждый раз новая, поэтому всегда 1
int32_t t_count(int32_t* out) { *out = ++calls; return 0; }
int32_t t_size(const uint8_t* data, uint32_t data_len, int32_t* out) { *out = (int32_t)data_len; return 0; }
int32_t t_unused(int32_t* out) { *out = 0; return 0; }
__attribute__((noinline)) static int down(int n) {
    volatile int here = n; // иначе clang превратит рекурсию в цикл
    return n == 0 ? 0 : down(n - 1) + here;
}
int32_t t_recurse(int32_t n, int32_t* out) { *out = down(n); return 0; }
int32_t t_fill(int32_t n, uint8_t* out, uint32_t out_cap, uint32_t* out_len) { *out_len = (uint32_t)n; if ((uint32_t)n <= out_cap) memset(out, 7, (size_t)n); return 0; }
"""
for name, (ctype, _) in NUMBERS.items():
    declaration += f"|   [result<{name}>]same_{name}({name}: x)\n"
    code += f"int32_t t_same_{name}({ctype} x, {ctype}* out) {{ *out = x; return 0; }}\n"

main = """use t

[string]text(result<string>: r)
|   if r.ok: return r.value
|   return r.error + " " + r.code

[string]number(result<i32>: r)
|   if r.ok: return "" + r.value
|   return r.error + " " + r.code

[i32]pure(array<u8>: data) @pure
|   return t.size(data)? else 0 - 1

[i32]worker(i32: n)
|   i32 good = 0
|   for i in range(200)
|   |   array<u8> data = make<u8>(n * 100 + i)
|   |   if (t.size(data)? else 0 - 1) == len(data): good += 1
|   |   array<u8> back = t.fill(n + 1)? else data
|   |   if len(back) == n + 1 and back[n] == 7->u8: good += 1
|   return good

[i32]main()
|   array<u8> data = [1, 2, 3]
|   array<u8> empty = []
|   echo(text(t.join("привет", (0 - 5)->i8, "", 2.5, data)))
|   echo(text(t.zero()))
|   echo(number(t.code(42)))
|   echo(number(t.code(0 - 42)))
|   echo(number(t.forever()))
|   echo(number(t.count()) + number(t.count()))
|   echo("" + pure(data) + " " + pure(empty))
|   echo(number(t.size(make<u8>(65532))) + " " + number(t.size(make<u8>(65533))))
|   array<u8> big = t.fill(65536)? else empty
|   array<u8> over = t.fill(65537)? else empty
|   echo("" + len(big) + " " + len(over))
|   // Четыре потока зовут плагин сразу, и каждый обязан получить свой ответ
|   a ^= spawn([i32]() -> worker(1))
|   b ^= spawn([i32]() -> worker(2))
|   c ^= spawn([i32]() -> worker(3))
|   d ^= spawn([i32]() -> worker(4))
|   echo("" + (wait(a)? else 0) + " " + (wait(b)? else 0) + " " + (wait(c)? else 0) + " " + (wait(d)? else 0))
""" + "".join(f"|   {name} v_{name} = {value}\n|   echo(\"\" + (t.same_{name}(v_{name})? else v_{name}) + \" \" + t.same_{name}(v_{name}).ok)\n"
              for name, (_, value) in NUMBERS.items()) + "|   return 0\n"

# Плагин с бесконечной рекурсией зовут на каждом шаге нашей бесконечной рекурсии, до самого дна стека.
# Должна выйти обычная паника языка, а не падение процесса
bottom = """use t

[i32]deep(i32: n)
|   array<i32> pad = [n, n]
|   result<i32> r = t.recurse(1000000000)
|   if r.ok: return 0
|   return deep(n + 1) + pad[0]

[i32]main()
|   echo("" + deep(0))
|   return 0
"""

expected = ["привет|-5||2.5|3", "plugin returned a string with a NUL byte -1", "plugin returned error 42 42",
            "plugin returned error 42 42", "module worked for too long -1", "11", "3 0",
            "65532 plugin input is bigger than 64 KiB -1", "65536 0", "400 400 400 400"] + [f"{value} true" for _, value in NUMBERS.values()]

with tempfile.TemporaryDirectory(prefix="ms plugins ") as directory:
    root = pathlib.Path(directory)
    (root / "t.ms").write_text(declaration)
    (root / "t.c").write_text(code)
    (root / "main.ms").write_text(main)

    # Плагин ещё не собран: понятная ошибка, а не падение
    missing = run(compiler, "run", "main.ms")
    assert missing.returncode != 0 and "ms plugin build" in missing.stderr, missing

    built = run(compiler, "plugin", "build", "t.ms", "t.c")
    assert built.returncode == 0, built.stderr

    assert run(compiler, "--compile", root / "program", "main.ms").returncode == 0
    for command in ([compiler, "run", "main.ms"], [compiler, "run", "main.ms", "--offOptimization"], [root / "program"]):
        result = run(*command)
        lines = result.stdout.splitlines()
        assert result.returncode == 0 and lines[:len(expected)] == expected, (command, result.returncode, result.stderr, lines)

    (root / "bottom.ms").write_text(bottom)
    # Стек 1 МБ вместо 8, чтобы до дна было недалеко
    assert run(compiler, "--compile", root / "bottom", "bottom.ms").returncode == 0
    result = run("bash", "-c", 'ulimit -s 1024 && exec "$0"', root / "bottom")
    assert result.returncode == 101 and "stack" in result.stderr.lower(), (result.returncode, result.stdout[-300:], result.stderr[-300:])

    # Объявление поменяли, а плагин старый
    (root / "t.ms").write_text(declaration.replace("[result<i32>]unused()", "[result<i64>]unused()"))
    stale = run(compiler, "run", "main.ms")
    assert stale.returncode != 0 and "Rebuild it" in stale.stderr, stale
    # Готовой программе файл плагина не нужен
    (root / "t.wasm").unlink()
    assert run(root / "program").stdout.splitlines() == expected
print("plugins passed")
