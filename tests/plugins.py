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
|   [result<string>]join(string: a, i8: n, string: b, f64: x, array<u8>: data, i32: size)
|   [result<string>]nothing()
|   [result<i32>]code(i32: value)
|   [result<i32>]forever()
|   [result<i32>]count()
|   [result<i32>]files()
|   [result<i32>]recurse(i32: n)
|   [result<i32>]spin(i32: n)
|   [result<i32>]add(i32: a, i32: b)
|   [result<void>]fill(array<u8>: data, i32: size, u8: value)
|   [result<void>]spoil(array<u8>: data)
|   [result<i32>]twice(array<i32>: a, array<i32>: b)
|   [result<void>]swap(array<u8>: to, array<u8>: from, u32: size)
|   [result<u32>]strlen(string: text)
|   [result<u32>]align(array<f64>: x, array<u8>: y)
"""
# Обычная библиотека: имена без приставок, никакого заголовка от ms
code = """#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
char* join(const char* a, int8_t n, const char* b, double x, const uint8_t* data, int size) {
    char* out = malloc(100);
    snprintf(out, 100, "%s|%d|%s|%g|%d", a, n, b, x, size ? data[size - 1] : -1);
    return out;
}
const char* nothing(void) { return NULL; }
int code(int value) { return value; }
int forever(void) { for (volatile int i = 0;; i++) {} }
static int calls; // память каждый раз новая, поэтому всегда 1
int count(void) { return ++calls; }
// Печать пропадает, файл не открывается, но сам модуль обязан загрузиться
int files(void) {
    printf("lost\\n");
    fflush(stdout);
    FILE* file = fopen("made_by_plugin.txt", "w");
    if (file) fclose(file);
    return file == NULL;
}
__attribute__((noinline)) static int down(int n) {
    volatile int here = n; // иначе clang превратит рекурсию в цикл
    return n == 0 ? 0 : down(n - 1) + here;
}
int recurse(int n) { return down(n); }
int spin(int n) { volatile int s = 0; while (s < n) s = s + 1; return s; }
int add(int a, int b) { return a + b; }
void fill(uint8_t* data, int size, uint8_t value) { memset(data, value, size); }
void spoil(uint8_t* data) { *(volatile uint8_t*)data = 99; abort(); }
int twice(int* a, int* b) { a[0] = 5; return b[0]; } // 5, если это один и тот же массив
void swap(uint8_t* to, const uint8_t* from, unsigned size) { memcpy(to, from, size); }
unsigned align(double* x, uint8_t* y) { return ((unsigned)x | (unsigned)y) % 16; }
"""
main = """use t

[string]text(result<string>: r)
|   if r.ok: return r.value
|   return r.error + " " + r.code

[string]number(result<i32>: r)
|   if r.ok: return "" + r.value
|   return r.error + " " + r.code

// Без массивов плагин чистый
[i32]pure(i32: n) @pure
|   return t.add(n, 1)? else 0

[i32]worker(i32: n)
|   i32 good = 0
|   for i in range(200)
|   |   array<u8> data = make<u8>(n * 100 + i)
|   |   if t.fill(data, len(data), n->u8).ok and data[len(data) - 1] == n->u8: good += 1
|   return good

// Пока плагин работает на своём стеке, другой поток запускает сборку мусора
[i32]caller()
|   i32 good = 0
|   for i in range(200)
|   |   array<string> mine = ["a" + i, "b" + i]
|   |   if (t.spin(200000)? else 0) == 200000 and mine[0] == "a" + i and mine[1] == "b" + i: good += 1
|   return good

[i32]garbage()
|   i32 n = 0
|   for i in range(400000)
|   |   array<string> junk = ["x" + i, "y" + i]
|   |   n += len(junk[0]) - len(junk[1])
|   return n

[i32]main()
|   array<u8> data = [1, 2, 3]
|   array<u8> empty = []
|   echo(text(t.join("привет", (0 - 5)->i8, "", 2.5, data, len(data))))
|   echo(text(t.join("", 0->i8, "b", 0.0, empty, 0)))
|   echo(text(t.nothing()))
|   echo(number(t.files()))
|   echo(number(t.code(42)) + " " + number(t.code(0 - 1)))
|   echo(number(t.forever()))
|   echo(number(t.count()) + number(t.count()))
|   echo("" + pure(4))
|   // Массив возвращается изменённым, но только если вызов удался
|   echo("" + t.fill(data, 2, 7->u8).ok + " " + data[0] + data[1] + data[2])
|   echo("" + t.spoil(data).ok + " " + data[0])
|   array<i32> one = [1]
|   array<i32> two = [2]
|   echo(number(t.twice(one, two)) + " " + one[0] + two[0] + " " + number(t.twice(one, one)))
|   array<u8> target = make<u8>(3)
|   echo("" + t.swap(target, data, 3->u32).ok + " " + target[0] + target[2])
|   // Функция прямо из libc, своего кода для неё в библиотеке нет
|   echo("" + (t.strlen("четыре")? else 0->u32))
|   array<f64> aligned = [1.0]
|   echo("" + (t.align(aligned, data)? else 9->u32))
|   // 5 МБ влезают в 16 МиБ, а 20 нет
|   array<u8> big = make<u8>(5000000)
|   echo("" + t.fill(big, len(big), 3->u8).ok + " " + big[4999999])
|   array<u8> huge = make<u8>(20000000)
|   echo(t.fill(huge, len(huge), 3->u8).error)
|   // Четыре потока зовут плагин сразу, и каждый обязан получить свой ответ
|   a ^= spawn([i32]() -> worker(1))
|   b ^= spawn([i32]() -> worker(2))
|   c ^= spawn([i32]() -> worker(3))
|   d ^= spawn([i32]() -> worker(4))
|   echo("" + (wait(a)? else 0) + " " + (wait(b)? else 0) + " " + (wait(c)? else 0) + " " + (wait(d)? else 0))
|   e ^= spawn([i32]() -> caller())
|   f ^= spawn([i32]() -> garbage())
|   echo("" + (wait(e)? else 0) + " " + (wait(f)? else 9))
|   // Глубина, которая не влезала, пока плагин работал на стеке программы
|   echo("deep " + t.recurse(10000).ok)
"""
expected = ["привет|-5||2.5|3", "|0|b|0|-1", "plugin returned NULL instead of a string -1", "1", "42 -1",
            "module worked for too long -1", "11", "5", "true 773", "false 7", "2 52 5", "true 73", "12", "0", "true 3",
            "plugin arguments do not fit in its memory", "200 200 200 200", "200 0", "deep true"]
# Каждый тип числа: аргумент, ответ и элемент массива
for name, (ctype, value) in NUMBERS.items():
    declaration += f"|   [result<{name}>]same_{name}({name}: x)\n|   [result<void>]move_{name}(array<{name}>: x)\n"
    code += f"{ctype} same_{name}({ctype} x) {{ return x; }}\nvoid move_{name}({ctype}* x) {{ x[1] = x[0]; }}\n"
    main += (f'|   {name} v_{name} = {value}\n|   echo("" + (t.same_{name}(v_{name})? else v_{name}) + " " + t.same_{name}(v_{name}).ok)\n'
             f'|   array<{name}> m_{name} = make<{name}>(3)\n|   m_{name}[0] = v_{name}\n'
             f'|   echo("" + t.move_{name}(m_{name}).ok + " " + (m_{name}[1] == v_{name}) + " " + (m_{name}[2] == m_{name}[1]))\n')
    expected += [f"{value} true", "true true false"]
main += "|   return 0\n"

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
    assert not (root / "made_by_plugin.txt").exists()

    (root / "bottom.ms").write_text(bottom)
    # Стек 1 МБ вместо 8, чтобы до дна было недалеко
    assert run(compiler, "--compile", root / "bottom", "bottom.ms").returncode == 0
    result = run("bash", "-c", 'ulimit -s 1024 && exec "$0"', root / "bottom")
    assert result.returncode == 101 and "stack" in result.stderr.lower(), (result.returncode, result.stdout[-300:], result.stderr[-300:])

    # Объявление поменяли, а плагин старый
    (root / "t.ms").write_text(declaration.replace("[result<i32>]recurse(i32: n)", "[result<i64>]recurse(i32: n)"))
    stale = run(compiler, "run", "main.ms")
    assert stale.returncode != 0 and "Rebuild it" in stale.stderr, stale
    assert not list(root.glob("*_plugin*")), list(root.iterdir())  # рядом с библиотекой остаётся только .wasm
    # Готовой программе файл плагина не нужен
    (root / "t.wasm").unlink()
    assert run(root / "program").stdout.splitlines() == expected

    def build(declared, source, name="bad.c", status=0, text=""):
        (root / "bad.ms").write_text(f'[extern]bad("bad.wasm")\n|   {declared}\n')
        (root / name).write_text(source + "\n")
        built = run(compiler, "plugin", "build", "bad.ms", name)
        assert built.returncode == status and text in built.stderr and (root / "bad.wasm").exists() == (status == 0), (declared, built.stderr)

    def use(body, status=0, text="", flags=("run",)):
        (root / "use.ms").write_text("use bad\n" + body)
        result = run(compiler, *flags, "use.ms")
        if "requires MONOSAFE" in result.stderr: return
        assert result.returncode == status and text in result.stdout + result.stderr, (body, result.stdout, result.stderr)

    # Ошибки в объявлении видно при сборке
    build("[result<i32>]nope()", "int f(void) { return 1; }", status=1, text="there is no C function 'nope'")
    build("[result<i32>]f(f64: x)", "int f(int x) { return x; }", status=1, text="the types of 'f'")
    build("[result<array<u8>>]f()", "int f(void) { return 1; }", status=1, text="its length is unknown")
    build("[result<i32>]f(array<string>: x)", "int f(char** x) { return 1; }", status=1, text="cannot be passed to a plugin")
    assert run(compiler, "plugin", "build", "bad.ms").returncode == 2

    # Имя как в библиотеке, даже если оно занято в самой обёртке; свой close; C++
    MAIN = '[i32]main()\n|   echo("got " + (bad.f(20)? else 0))\n|   return 0\n'
    build("[result<i32>]f(i32: x)", "int close(int fd) { return fd + 1; }\nint f(int x) { return close(x); }")
    use(MAIN, text="got 21")
    build("[result<i32>]f(i32: x)", '#include <vector>\nextern "C" int f(int x) { std::vector<int> v(x, 2); int s = 0; for (int i : v) s += i; return s; }', "bad.cpp")
    use(MAIN, text="got 40")

    # Плагин меняет массив: из @pure его не позвать, константу не передать, а --verify не верит старым значениям
    build("[result<void>]f(array<i32>: x)", "void f(int* x) { x[0] = 0; }")
    use("[void]g(array<i32>: x) @pure\n|   _ ^= bad.f(x)\n[i32]main()\n|   return 0\n", 1, "Pure function cannot call impure")
    use("[i32]main()\n|   const array<i32> x = [1]\n|   _ ^= bad.f(x)\n|   return 0\n", 1, "Constant 'x'")
    CHECK = "[i32]one(i32: x)\n|   requires x == 1\n|   return 0\n[i32]main()\n|   array<i32> x = [1]\n"
    use(CHECK + "|   return one(x[0])\n", 0, flags=("--verify-strict",))
    use(CHECK + "|   _ ^= bad.f(x)\n|   return one(x[0])\n", 1, "one", flags=("--verify-strict",))

# Потолок памяти из monoscript.toml. Плагин растит память страницами по 64 КиБ до отказа и возвращает, сколько вышло МиБ
GROW = """#include <stddef.h>
int size(void) {
    while (__builtin_wasm_memory_grow(0, 1) != (size_t)-1) {}
    return (int)(__builtin_wasm_memory_size(0) / 16);
}
"""
# app -> mid -> low, у каждого пакета свой плагин
PACKAGES = {"app": "one", "mid": "two", "low": "three"}
DEPENDS = {"app": 'mid = { path = "../mid" }', "mid": 'low = { path = "../low" }', "low": ""}

with tempfile.TemporaryDirectory(prefix="ms_plugin_memory_") as directory:
    top = pathlib.Path(directory).resolve()

    def limits(**plugins):
        for name in PACKAGES:
            (top / name / "monoscript.toml").write_text(
                f'[package]\nname = "{name}"\n[dependencies]\n{DEPENDS[name]}\n' + plugins.get(name, ""))

    def sizes(expected):
        result = run(compiler, "run")
        assert result.returncode == 0 and result.stdout.splitlines()[0] == expected, (expected, result.stdout, result.stderr)
        assert "may use" not in result.stderr, result.stderr  # предупреждают только сборка и проверка

    for name, plugin in PACKAGES.items():
        root = top / name / "src"
        root.mkdir(parents=True)
        (root / f"{plugin}.ms").write_text(f'[extern]{plugin}("{plugin}.wasm")\n|   [result<i32>]size()\n')
        (root / f"{plugin}.c").write_text(GROW)
        built = run(compiler, "plugin", "build", f"{plugin}.ms", f"{plugin}.c")
        assert built.returncode == 0, built.stderr
    (top / "low/src/low.ms").write_text("use three\n[i32]lowSize()\n|   return three.size()? else 0 - 1\n")
    (top / "mid/src/mid.ms").write_text("use two, low\n[string]midSize()\n|   return (two.size()? else 0 - 1) + \" \" + low.lowSize()\n")
    (top / "app/src/main.ms").write_text("use one, mid\n[i32]main()\n|   echo((one.size()? else 0 - 1) + \" \" + mid.midSize())\n|   return 0\n")
    root = top / "app"

    limits()
    sizes("16 16 16")
    limits(app="[plugins]\nmemory = 32\n", low="[plugins]\nmemory = 24\n")
    sizes("32 16 24")  # у зависимости её собственный потолок
    limits(app="[plugins]\nmemory = 32\n[plugins.limits]\none = 40\n", mid="[plugins.limits]\nlow.three = 48\n", low="[plugins.limits]\nthree = 20\n")
    sizes("40 16 48")  # mid ближе к программе, чем low
    limits(app="[plugins.limits]\nlow.three = 18\n", mid="[plugins.limits]\nlow.three = 48\n")
    sizes("16 16 18")  # а программа главнее всех
    limits(app="[plugins]\nmax_memory = 20\n", mid="[plugins]\nmemory = 4096\nmax_memory = 4096\n")
    sizes("16 20 16")

    limits(app="[plugins]\nmemory = 64\n", low="[plugins]\nmemory = 100\n")
    loud = ["Plugin 'three' of package 'low' may use 100 MiB", str(top / "low" / "monoscript.toml"), "plugins.limits.low.three"]
    sizes("64 16 100")
    result = run(compiler, "build")
    assert result.returncode == 0 and result.stderr.count("may use") == 1 and all(text in result.stderr for text in loud), result.stderr
    assert run(root / "build/app").stdout == "64 16 100\n"  # потолок вшит в программу
    result = run(compiler, "check", "--verify")
    if "requires MONOSAFE" not in result.stderr:
        assert result.returncode == 0 and result.stderr.count("may use") == 1, result.stderr
    assert "may use" not in run(compiler, "check").stderr

    for text, message in [("[plugins]\nmemory = 0\n", "from 1 to 4096"), ("[plugins]\nmemory = 4097\n", "from 1 to 4096"),
                          ('[plugins]\nmemory = "32"\n', "from 1 to 4096"), ("[plugins]\nmemroy = 32\n", "unknown key 'memroy'"),
                          ("[plugins.limits]\nlwo.three = 32\n", "no dependency 'lwo'")]:
        limits(app=text)
        result = run(compiler, "run")
        assert result.returncode == 1 and message in result.stderr, (text, result.stderr)
print("plugins passed")
