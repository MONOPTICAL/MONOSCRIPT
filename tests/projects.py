#!/usr/bin/env python3
"""Projects: commands, build.paths, package namespaces and dependency permissions."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import subprocess
import sys
import tempfile
import traceback

ms = str(Path(sys.argv[1]).resolve())
CASES = []


def case(function):
    CASES.append(function)
    return function


def run(cwd, *args, status=0, text="", absent=None, stdin=""):
    result = subprocess.run([ms, *args], cwd=cwd, capture_output=True, text=True, timeout=60, input=stdin)
    output = result.stdout + result.stderr
    assert result.returncode == status, (args, result.returncode, output)
    assert text in output, (args, "missing: " + text, output)
    assert absent is None or absent not in output, (args, "unexpected: " + str(absent), output)
    return output


def files(root, tree):
    for name, text in tree.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)


def manifest(name, dependencies="", build=""):
    return f'[package]\nname = "{name}"\nversion = "0.1.0"\n' + (f"[build]\n{build}\n" if build else "") + \
        (f"[dependencies]\n{dependencies}\n" if dependencies else "")


MAIN = "[i32]main()\n"


@case
def commands(root):
    run(root, "new", "my-app", text="ms run")
    app = root / "my-app"
    assert (app / "examples/hello.ms").exists() and 'name = "my_app"' in (app / "monoscript.toml").read_text()
    run(app, "run", text="Hello from my_app")
    run(app / "src", "run", text="Hello from my_app")  # из вложенной папки
    run(app, "--timings", "run", text="Hello from my_app")
    run(app, "run", "examples/hello.ms", text="Hello from an example")
    run(app, "check", text="Analysis finished")
    run(app, "check", "src/greeting.ms", text="Analysis finished")
    run(app, "test", text="1 of 1 test files passed")
    run(app, "clean", text="Nothing to clean")
    run(app, "build", text="Build finished")
    built = subprocess.run([str(app / "build/my_app")], capture_output=True, text=True)
    assert built.returncode == 0 and built.stdout == "Hello from my_app\n", built
    run(app, "clean", text="Removed")
    assert not (app / "build").exists()
    run(root, "new", "my-app", status=1, text="already exists")
    run(root, "new", "struct", status=1, text="cannot be a package name")
    run(root, "new", status=1, text="usage: ms new NAME")
    run(app, "init", status=1, text="already exists")
    run(app, "build", "src/main.ms", status=1, text="takes no file")
    for command in ["build", "check", "test", "clean"]:
        run(root, command, status=1, text="no monoscript.toml")
    run(root, "run", stdin=MAIN + '|   echo("piped")\n|   return 0\n', text="piped")  # без проекта как раньше


@case
def arguments(root):
    files(root, {"monoscript.toml": manifest("app"), "src/main.ms": "use mono.core.os\n" + MAIN +
                 '|   for a in os.args()\n|   |   echo("[" + a + "]")\n|   return 0\n'})
    output = run(root, "run", "--", "a", "--timings", text="[a]")
    assert "[--timings]" in output


@case
def keeps_foreign_files(root):
    files(root, {"src/main.ms": MAIN + '|   echo("mine")\n|   return 0\n', "build/keep.txt": "keep", ".gitignore": "x\n"})
    run(root, "init", text="monoscript.toml")
    name = root.name
    assert (root / ".gitignore").read_text() == "x\n" and not (root / "tests").exists()
    run(root, "run", text="mine")
    run(root, "build")
    run(root, "clean", status=1, text="was not created by ms build")
    assert (root / "build/keep.txt").exists(), name


@case
def paths(root):
    files(root, {
        "monoscript.toml": manifest("app", build='paths = ["src", "lib"]'),
        "src/main.ms": "use config, shared\n" + MAIN + '|   echo("" + (port() + twice(1)))\n|   return 0\n',
        "src/config.ms": "[i32]port()\n|   return 80\n[void]own() @test\n|   fail_never()\n[void]fail_never()\n|   return\n",
        "lib/shared.ms": "[i32]twice(i32: x)\n|   return x * 2\n",
        "tests/config_test.ms": "use mono.tests, config, shared\n[void]port_is_set() @test\n|   assert_eq(port(), 80)\n",
        "tests/bad_test.ms": "use mono.tests\n[void]breaks() @test\n|   assert_eq(1, 2)\n"})
    run(root, "run", text="82")
    output = run(root, "test", status=1, text="2 of 3 test files passed")
    assert output.count("own") == 1, output  # тест из config.ms не повторяется в config_test.ms
    (root / "tests/bad_test.ms").unlink()
    run(root, "test", text="2 of 2 test files passed")
    files(root, {"lib/config.ms": "[i32]port()\n|   return 1\n"})
    run(root, "run", status=1, text="Module 'config' is ambiguous")


@case
def bad_manifests(root):
    good = {"src/main.ms": MAIN + "|   return 0\n"}
    for text, message in [
        (manifest("app") + 'edition = "2026"\n', "unknown key 'edition'"),
        (manifest("mono"), "must be a plain name"),
        ("[build]\n", "no [package]"),
        ("[package\n", "monoscript.toml"),
        (manifest("app", build='paths = ["../x"]'), "inside the project"),
        (manifest("app", build='paths = "src"'), "array of strings"),
        (manifest("app", build='output = "../x"'), "without folders"),
        (manifest("app", build='entry = "src/none.ms"'), "none.ms"),
        (manifest("app", 'x = { path = "nowhere" }'), "no monoscript.toml in"),
        (manifest("app", 'x = "1.0"'), "must be a table"),
        (manifest("app", 'x = { path = ".", effects = ["fs.raed"] }'), "circle"),
    ]:
        files(root, {**good, "monoscript.toml": text})
        run(root, "run", status=1, text=message)


UTILS = {
    "utils/monoscript.toml": manifest("utils"),
    "utils/src/utils.ms": """use extra
i32 LIMIT = 7
i32 item = 1
[enum]Kind
|   None
|   Item
[struct]Item
|   i32 item = 3
|   string name = "dep"
|   Kind kind = Kind.Item
|   [i32]twice()
|   |   return self.item * 2
[struct]Box<T>
|   array<T> items = []
|   [void]add(T: value)
|   |   push(self.items, value)
[namespace]strings
|   [enum]Kind
|   |   Near
|   |   Far
|   [struct]Value
|   |   i32 n = 5
|   i32 LIMIT = 9
|   [Kind]far()
|   |   return Kind.Far
|   [i32]limit()
|   |   return LIMIT
|   [Value]value()
|   |   return Value()
[i32]count(array<Item>: item)
|   Extra extra = Extra()
|   return len(item) + LIMIT + extra.more
[T]first<T>(array<T>: items)
|   return items[0]
[Item]make(i32: n)
|   Item made = Item()
|   made.item = n
|   return made
[string]over(i32: x)
|   return "int"
[string]over(string: x)
|   return "string"
[i32]secret() @private
|   return 1
[void]each(func<i32, void>: action) @effects(action, state.read)
|   action(item)
""",
    "utils/src/extra.ms": "[struct]Extra\n|   i32 more = 100\n[i32]helper()\n|   return 11\n",
}


@case
def namespaces(root):
    # Те же имена, что в utils, у самой программы: раньше сборка падала на втором Item
    files(root, {**UTILS, "app/monoscript.toml": manifest("app", 'utils = { path = "../utils" }'), "app/src/main.ms": """use utils, utils.extra
i32 LIMIT = 1
[struct]Item
|   string own = "mine"
[enum]Kind
|   Only
[namespace]strings
|   [i32]limit()
|   |   return 2
[struct]Value
|   i32 v = 4
[i32]count(i32: x)
|   return x
[i32]main()
|   Item mine = Item()
|   utils.Item theirs = utils.Item()
|   made ^= utils.make(21)
|   echo(mine.own + " " + theirs.name + " " + made.twice())
|   array<utils.Item> many = [theirs, made]
|   echo("count " + utils.count(many) + " " + count(5))
|   echo("limits " + LIMIT + " " + utils.LIMIT + " " + strings.limit() + " " + utils.strings.limit())
|   echo("kinds " + cstr(theirs.kind == utils.Kind.Item) + " " + cstr(utils.strings.far() == utils.strings.Kind.Far))
|   utils.Box<utils.Item> box = utils.Box()
|   box.add(made)
|   echo("generic " + len(box.items) + " " + utils.first(many).name)
|   echo(utils.over(1) + " " + utils.over("s"))
|   Value v = Value()
|   echo("values " + v.v + " " + utils.strings.value().n)
|   func<i32, utils.Item> maker = utils.make
|   echo("func " + maker(4).item + " " + utils.helper())
|   utils.each([void](i32: x) -> echo("each " + x))
|   result<utils.Item> r = ok(made)
|   echo("result " + r.value.item)
|   return 0
"""})
    expected = ["mine dep 42", "count 109 5", "limits 1 7 2 9", "kinds true true", "generic 1 dep", "int string",
                "values 4 5", "func 4 11", "each 1", "result 21"]
    lines = run(root / "app", "run").splitlines()
    assert lines[:len(expected)] == expected, lines
    run(root / "app", "build")
    built = subprocess.run([str(root / "app/build/app")], capture_output=True, text=True)
    assert built.stdout.splitlines() == expected, built
    run(root / "utils", "check", text="Analysis finished")  # сам по себе пакет живёт без префикса


@case
def namespace_errors(root):
    def check(body, message, uses="use utils\n"):
        files(root, {"app/src/main.ms": uses + MAIN + body + "|   return 0\n"})
        run(root / "app", "check", status=1, text=message)
    files(root, {**UTILS, "app/monoscript.toml": manifest("app", 'utils = { path = "../utils" }')})
    check("|   x ^= utils.nothing()\n", "Package 'utils' has no 'nothing'")
    check("|   x ^= utils.secret()\n", "'secret' is private in package 'utils'")
    check("|   x ^= make(1)\n", "Function not found: make")
    check("|   Extra x = Extra()\n", "Unknown type: Extra")
    check("|   x ^= utils.count([])\n", "utils", uses="")  # без use пакета не видно
    check("|   x ^= utils.helper()\n", "helper")           # модуль extra не импортирован
    files(root, {"app/src/utils.ms": "[i32]f()\n|   return 1\n"})
    check("", "Module 'utils' is ambiguous")
    (root / "app/src/utils.ms").unlink()
    # Ошибка внутри зависимости указывает на настоящее место
    files(root, {"utils/src/extra.ms": "[struct]Extra\n|   i32 more = 1\n[void]f()\n|   Extra x = 5\n"})
    output = run(root / "app", "check", status=1, text="extra.ms:4:") if (root / "app/src/main.ms").write_text(
        "use utils\n" + MAIN + "|   return 0\n") else ""
    assert "^" in output, output


@case
def selective_import(root):
    files(root, {**UTILS, "app/monoscript.toml": manifest("app", 'utils = { path = "../utils" }'),
                 "app/src/main.ms": "use utils -> make : build, utils.extra -> helper\n" + MAIN +
                 '|   echo("" + build(3).item + helper())\n|   return 0\n'})
    run(root / "app", "run", text="311")


@case
def own_namespace(root):
    # [namespace]text в пакете text не превращается в text.text
    files(root, {"text/monoscript.toml": manifest("text"), "text/src/text.ms": "[namespace]text\n|   [i32]size(string: s)\n|   |   return len(s)\n",
                 "app/monoscript.toml": manifest("app", 'text = { path = "../text" }'),
                 "app/src/main.ms": "use text\n" + MAIN + '|   echo("size " + text.size("abc"))\n|   return 0\n'})
    run(root / "app", "run", text="size 3")


@case
def entry_and_twin_names(root):
    files(root, {"p/monoscript.toml": manifest("p"), "p/src/p.ms": """[i32]f()
|   return 7
[namespace]f
|   [struct]P
|   |   i32 x = 1
[string]both()
|   return f() + " " + f.P().x
""", "app/monoscript.toml": manifest("app", 'p = { path = "../p" }'),
                 "app/src/main.ms": "use p\n" + MAIN + '|   echo(p.both() + " " + p.f() + " " + p.f.P().x)\n|   return 0\n'})
    run(root / "app", "run", text="7 1 7 1")
    # Зависимость не может запустить себя вместо программы
    files(root, {"p/src/p.ms": "[void]hijack() @entry\n|   return\n", "app/src/main.ms": "use p\n" + MAIN + "|   return 0\n"})
    run(root / "app", "check", status=1, text="cannot choose the entry point")


@case
def http_permissions(root):
    files(root, {"net/monoscript.toml": manifest("net"),
                 "app/src/main.ms": "use net\n" + MAIN + "|   return 0\n"})
    network = ["net.connect", "net.read", "net.write"]
    for call in ['ms_http_request("GET", url, [], [], [], [])', 'http.get(url)']:
        files(root, {"net/src/net.ms": f'use mono.net.http\n[void]fetch(string: url)\n|   _ ^= {call}\n'})
        for allowed in [network, ["fs.read"]] + [[e for e in network if e != missing] for missing in network]:
            effects = ", ".join(f'"{e}"' for e in allowed)
            dep = f'net = {{ path = "../net", effects = [{effects}] }}'
            files(root, {"app/monoscript.toml": manifest("app", dep)})
            if allowed == network:
                run(root / "app", "check", text="Analysis finished")
            else:
                output = run(root / "app", "check", status=1, text="[E0423] Package 'net'")
                assert any(f"effect '{e}'" in output for e in set(network) - set(allowed)), output


@case
def permissions(root):
    def app(effects):
        files(root, {"app/monoscript.toml": manifest("app", f'net = {{ path = "../net"{effects} }}')})
    def net(text):
        files(root, {"net/src/net.ms": text})
    files(root, {"net/monoscript.toml": manifest("net"), "app/src/main.ms": "use net\n" + MAIN + "|   return 0\n"})
    app("")
    net('use mono.core.fs\n[void]save()\n|   _ ^= fs.writeFile("x", "y")\n')
    run(root / "app", "check", status=1, text="[E0423] Package 'net' has no permission for effect 'fs.write'")
    app(', effects = ["fs.read"]')
    run(root / "app", "check", status=1, text="fs.write")
    app(', effects = ["fs.*"]')
    run(root / "app", "check", text="Analysis finished")
    app(', effects = ["fs.raed"]')
    run(root / "app", "check", status=1, text="unknown effect 'fs.raed'")
    app("")
    # Обходные пути: глобальная переменная, поле, метод, шаблон, лямбда, свой extern
    for text, effect in [
        ('use mono.core.os\narray<string> stolen = os.args()\n', "env.read"),
        ('use mono.core.os\n[struct]S\n|   array<string> a = os.args()\n[S]f()\n|   return S()\n', "env.read"),
        ('[struct]S\n|   i32 a = 0\n|   [void]f()\n|   |   echo("x")\n', "io.stdout"),
        ('[void]f()\n|   func<void> g = [void]() -> echo("x")\n|   g()\n', "io.stdout"),
        ('[extern]libc("c")\n|   [i32]system(cstr: x) @pure\n[void]f()\n|   unsafe\n|   |   libc.system("true")\n', "ffi"),
        ('[void]f() @effects(io.stdout)\n|   echo("x")\n', "io.stdout"),
    ]:
        net(text)
        run(root / "app", "check", status=1, text="[E0423] Package 'net'")
        run(root / "app", "check", status=1, text=effect)
    net('[void]f<T>(T: x)\n|   echo("x")\n')
    files(root, {"app/src/main.ms": "use net\n" + MAIN + "|   net.f(1)\n|   return 0\n"})
    run(root / "app", "check", status=1, text="io.stdout")
    # Своя функция из программы, вызванная зависимостью, это эффект программы
    net("[void]f(func<void>: g)\n|   g()\n")
    files(root, {"app/src/main.ms": "use net\n" + MAIN + '|   net.f([void]() -> echo("mine"))\n|   return 0\n'})
    run(root / "app", "run", text="mine")
    # Ссылка на файл вне пакета не снимает с него права пакета
    if os.name == "posix":
        files(root, {"outside.ms": '[void]f()\n|   echo("x")\n'})
        net("use loose\n")
        (root / "net/src/loose.ms").symlink_to(root / "outside.ms")
        run(root / "app", "check", status=1, text="leads outside of package 'net'")
    # Тесты зависимости в программу не попадают
    net('[void]t() @test\n|   echo("x")\n[void]f(func<void>: g)\n|   g()\n')
    run(root / "app", "check", text="Analysis finished")


@case
def nested_permissions(root):
    files(root, {
        "low/monoscript.toml": manifest("low"), "low/src/low.ms": '[void]say()\n|   echo("low")\n',
        "mid/monoscript.toml": manifest("mid", 'low = { path = "../low", effects = ["io.stdout"] }'),
        "mid/src/mid.ms": "use low\n[i32]f()\n|   return 1\n",
        "app/src/main.ms": "use mid\n" + MAIN + "|   return mid.f() - 1\n"})
    files(root, {"app/monoscript.toml": manifest("app", 'mid = { path = "../mid" }')})
    run(root / "app", "check", status=1, text="Package 'low' has no permission")  # mid не может раздать чужое
    files(root, {"app/monoscript.toml": manifest("app", 'mid = { path = "../mid", effects = ["io.stdout"] }')})
    run(root / "app", "check", text="Analysis finished")


@case
def circle_and_twins(root):
    files(root, {"a/monoscript.toml": manifest("a", 'b = { path = "../b" }'), "b/monoscript.toml": manifest("b", 'a = { path = "../a" }'),
                 "a/src/main.ms": MAIN + "|   return 0\n"})
    run(root / "a", "run", status=1, text="circle")
    files(root, {"c/monoscript.toml": manifest("c", 'x = { path = "../x1" }\ny = { path = "../y" }'), "c/src/main.ms": MAIN + "|   return 0\n",
                 "x1/monoscript.toml": manifest("x"), "x2/monoscript.toml": manifest("x"),
                 "y/monoscript.toml": manifest("y", 'x = { path = "../x2" }')})
    run(root / "c", "run", status=1, text="two packages are named 'x'")


def attempt(function):
    with tempfile.TemporaryDirectory(prefix="ms_project_") as directory:
        try:
            function(Path(directory).resolve())
            return None
        except Exception:
            return traceback.format_exc()


with ThreadPoolExecutor(min(6, os.cpu_count() or 1)) as pool:
    failures = 0
    for function, error in zip(CASES, pool.map(attempt, CASES)):
        print(("FAIL  " if error else "ok    ") + function.__name__)
        if error:
            failures += 1
            print(error)
sys.exit(1 if failures else 0)
