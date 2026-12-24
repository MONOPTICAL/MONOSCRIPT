#!/usr/bin/env python3
"""Exercise compiler argv boundaries and native string/input ABI in both modes."""
import os
import pathlib
import subprocess
import sys
import tempfile

compiler = str(pathlib.Path(sys.argv[1]).resolve())


def run(args, **kwargs):
    return subprocess.run(args, capture_output=True, text=True, timeout=30, **kwargs)


with tempfile.TemporaryDirectory(prefix="ms paths ") as directory:
    root = pathlib.Path(directory)
    source = root / "hello source.ms"
    source.write_text('[i32]main()\n|   echo("hello")\n|   return 0\n')
    # These characters must remain filename bytes, including in the object file path and gcc argv.
    for name in ["output with spaces", "output'quote", "output;echo INJECTED", "output$(echo INJECTED)", "output`echo INJECTED`"]:
        binary = root / name
        built = run([compiler, "--compile", str(binary), str(source)])
        assert built.returncode == 0, (name, built.stdout, built.stderr)
        executed = run([str(binary)])
        assert executed.returncode == 0 and executed.stdout == "hello\n", executed
    source.write_text('[i32]main()\n|   result<string> r = input()\n|   if !r.ok\n|   |   echo("error " + r.code)\n|   |   echo(r.error)\n|   |   return 0\n|   string s = r.value\n|   echo("" + len(s))\n|   echo(s)\n|   return 0\n')
    binary = root / "input"
    two_source = root / "two.ms"
    two_source.write_text('[i32]main()\n|   result<string> a = input()\n|   if !a.ok: echo("error " + a.code)\n|   result<string> b = input()\n|   if b.ok: echo(b.value)\n|   return 0\n')
    two_lines = root / "two"
    assert run([compiler, "--compile", str(two_lines), str(two_source)]).returncode == 0
    built = run([compiler, "--compile", str(binary), str(source)])
    assert built.returncode == 0, built.stderr
    for command in [[compiler, "run", str(source)], [compiler, "run", str(source), "--offOptimization"], [str(binary)]]:
        for data, expected in [("abc\n", "3\nabc\n"), ("\n", "0\n\n"), ("", "error 7\nend of input\n"), ("last", "4\nlast\n"), ("x" * 200 + "\n", "200\n" + "x" * 200 + "\n"), ("abc\r\n", "3\nabc\n")]:
            result = run(command, input=data)
            assert result.returncode == 0 and result.stdout.startswith(expected), (command, result)
        result = run(command, input="a\0b\n")
        assert result.returncode == 0 and result.stdout.startswith("error 1\ninput contains a NUL byte\n"), result
        # Плохая строка прочитана целиком: следующий input() получает следующую
        result = run([str(two_lines)] if command == [str(binary)] else command[:2] + [str(two_source)] + command[3:], input="a\0b\nnext\n")
        assert result.returncode == 0 and result.stdout.startswith("error 1\nnext\n"), (command, result)
        result = run(command, input="x" * 65535 + "\n")
        assert result.returncode == 0 and result.stdout.startswith("65535\n" + "x" * 65535 + "\n"), result
        result = run(command, input="x" * 65536 + "\n")
        assert result.returncode == 0 and result.stdout.startswith("error 2\ninput line is too long\n"), result
        # Хвост длинной строки дочитан: следующий input() получает следующую строку
        result = run([str(two_lines)] if command == [str(binary)] else command[:2] + [str(two_source)] + command[3:], input="x" * 70000 + "\nnext\n")
        assert result.returncode == 0 and result.stdout.startswith("error 2\nnext\n"), (command, result)
    # Функция берётся из названной библиотеки, даже если abs есть и в libc
    if sys.platform.startswith("linux"):
        (root / "foo.c").write_text("int abs(int a) { return a + 2000; }\nint only_foo(int a) { return a + 1; }\n")
        built = run(["gcc", "-shared", "-fPIC", "-fno-builtin", "-o", str(root / "libfoo.so"), str(root / "foo.c")])
        assert built.returncode == 0, built
        env = dict(os.environ, LD_LIBRARY_PATH=directory, LIBRARY_PATH=directory)
        source.write_text('[extern]foo("foo")\n|   [i32]abs(i32: a)\n|   [i32]only_foo(i32: a)\n[void]main()\n|   unsafe\n|   |   echo(cstr(foo.abs(1)) + " " + foo.only_foo(1))\n')
        built = run([compiler, "--compile", str(binary), str(source)], env=env)
        assert built.returncode == 0, built
        for command in [[compiler, "run", str(source)], [compiler, "run", str(source), "--offOptimization"], [str(binary)]]:
            result = run(command, env=env)
            assert result.returncode == 0 and result.stdout.startswith("2001 2\n"), (command, result)
        # GC_malloc есть в процессе ms, но не в libm
        source.write_text('[extern]m("m")\n|   [ptr<void>]GC_malloc(usize: n)\n[void]main()\n|   unsafe\n|   |   echo(cstr(ptrNull(m.GC_malloc(8))))\n')
        result = run([compiler, "run", str(source)])
        assert result.returncode == 1 and "has no function 'GC_malloc'" in result.stderr, result
print("CLI paths and input ABI passed")
