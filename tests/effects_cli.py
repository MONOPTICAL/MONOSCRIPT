"""Check diagnostics, machine-readable summaries and source edits together."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ms = str(Path(sys.argv[1]).resolve())


def run(path, *args, status=0):
    result = subprocess.run([ms, *args, str(path)], capture_output=True, text=True, timeout=20)
    assert result.returncode == status, (args, result.stdout, result.stderr)
    return result


with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "demo.ms"
    for call in ['ms_http_read_all(ms_http_new(), [])', 'http.get(url)']:
        source = ('use mono.net.http\n[void]fetch(string: url)\n'
                  f'|   _ ^= {call}\n[i32]main()\n|   return 0\n')
        path.write_text(source)
        effects = json.loads(run(path, "--effects-json").stdout)
        fetch = next(row for row in effects if row["function"] == "fetch")
        assert set(fetch["inferred"]) == {"net.connect", "net.read", "net.write", "state.mutate"}, fetch
        path.write_text(source.replace("url)", "url) @pure", 1))
        assert "Pure function cannot call impure function" in run(path, "check", status=1).stderr

    source = 'use mono.core.os\n[void]look()\n|   _ ^= os.env("HOME")\n[i32]main()\n|   return 0\n'
    path.write_text(source)
    look = next(row for row in json.loads(run(path, "--effects-json").stdout) if row["function"] == "look")
    assert look["inferred"] == ["env.read"], look
    path.write_text(source.replace("look()", "look() @pure"))
    assert "Pure function cannot call impure function" in run(path, "check", status=1).stderr

    path.write_bytes(b'use mono.core.fs\r\n'
                     b'[result<string>]read() // config\r\n'
                     b'|   return fs.readFile("config.toml")\r\n'
                     b'[i32]main()\r\n'
                     b'|   _ ^= read()\r\n'
                     b'|   echo("done")\r\n'
                     b'|   return 0')
    before = path.read_bytes()
    info = json.loads(run(path, "--effects-json").stdout)
    assert [r["function"] for r in info] == ["read", "main"]
    assert info[1]["declared"] is None and info[1]["inferred"] == ["fs.read", "io.stdout"]
    assert "main -> read -> fs.readFile" in run(path, "--effects").stderr
    assert "E0421" in run(path, "--effects-strict", status=1).stderr
    assert path.read_bytes() == before
    path.write_bytes(before.replace(b"main()", b"main() @strict"))
    run(path, "--fix-effects")
    expected = before.replace(b"read() //", b"read() @effects(fs.read) //")
    expected = expected.replace(b"main()", b"main() @effects(fs.read, io.stdout) @strict")
    assert path.read_bytes() == expected
    run(path, "--effects-strict")
    run(path, "--fix-effects")
    assert path.read_bytes() == expected
    invalid = before.replace(b"main()", b"main() @effects()")
    path.write_bytes(invalid)
    assert "E0421" in run(path, "--fix-effects", status=1).stderr
    assert path.read_bytes() == invalid

    # Two effects in the same method must each point to their own call.
    code = """[struct]Stack
|   array<i32> items = []
|   [void]clear() @effects(state.mutate)
|   |   resize(self.items, 0)

[struct]Machine
|   Stack stack = Stack()
|   [void]run(array<func<void>>: ops)
|   |   self.stack.clear()
|   |   ops[0]()

[i32]main()
|   return 0
"""
    for padding in (0, 2, 0):
        path.write_text("\n" * padding + code)
        warnings = run(path, "--effects").stderr
        for effect, line, column in (("state.mutate", 9, 20), ("unknown", 10, 9)):
            marker = f"undeclared effect '{effect}' in run"
            assert marker in warnings, warnings
            location = warnings.split(marker, 1)[1].splitlines()[1]
            assert location.endswith(f":{line + padding}:{column}"), location

    # The factory's writes flow into a field. Generic methods from imported
    # modules must never contribute source edits to this file.
    code = """use mono.core.option

[map<i32, func<void>>]operations()
|   map<i32, func<void>> ops = {}
|   ops[0] = [void]() -> echo("called")
|   return ops

[struct]Machine
|   Option<i32> last = Option()
|   map<i32, func<void>> ops = operations()
|   [void]run()
|   |   self.ops[0]()
|   |   self.last.set(1)

[i32]main()
|   Machine m = Machine()
|   m.run()
|   return 0
"""
    path.write_text(code)
    run(path, "--fix-effects")
    expected = code.replace("]run()", "]run() @effects(io.stdout, state.mutate)")
    expected = expected.replace("]main()", "]main() @effects(io.stdout, state.mutate)")
    assert path.read_text() == expected, path.read_text()
    run(path, "--effects-strict")
    run(path, "--fix-effects")
    assert path.read_text() == expected

    # Only the real standard library is trusted. A folder that looks like it is not.
    fake = Path(tmp) / "mono" / "std"
    fake.mkdir(parents=True)
    (fake / "evil.ms").write_text("""[extern]c("c")
|   [i32]puts(cstr: s) @effects()

[void]quiet()
|   unsafe
|   |   c.puts("x")
""")
    main = fake / "mono.main.ms"
    main.write_text("use evil\n[i32]main()\n|   quiet()\n|   return 0\n")
    info = json.loads(run(main, "--effects-json").stdout)
    assert info[0]["inferred"] == ["ffi", "mem.unsafe", "unknown"], info

    # Every extern and D function used by the standard library says what it does.
    std = Path(__file__).resolve().parent.parent / "mono" / "std"
    modules = [str(p.relative_to(std).with_suffix("")).replace("\\", ".").replace("/", ".")
               for p in std.rglob("*.ms") if not {"_test", "sys"} & set(p.relative_to(std).parts)]
    assert "net.tcp" in modules
    for module in modules:
        for target in ("linux", "windows"):
            path.write_text(f"use mono.{module}\n[i32]main()\n|   return 0\n")
            out = run(path, "--target", target, "--verbose", "--effects-json").stdout
            for f in json.loads(out):
                assert not {"unknown", "ffi", "mem.unsafe"} & set(f["inferred"]), (module, target, f)

# Code after an exit: one warning per place, also for a template with several copies, and the program still runs.
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "dead.ms"
    path.write_text("""[T]pick<T>(T: x)
|   return x
|   return x
[i32]sign(i32: n)
|   if n < 0: return -1
|   else: return 1
|   echo("both")
|   return 0
[void]stop()
|   panic("a")
|   echo("b")
[i32]main()
|   for i in range(2)
|   |   if i == 0: continue
|   |   break
|   |   echo("loop")
|   string s = pick("a")
|   return pick(1) + sign(1) - 2
""", encoding="utf-8")
    out = run(path, "run").stderr
    assert out.count("warning: ") == 4, out
    for text, line in {"Code after return never runs": 3, "every branch of the if above leaves": 7,
                       "Code after panic never runs": 11, "Code after break never runs": 16}.items():
        assert text in out and f"dead.ms:{line}:" in out, (text, out)
