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
    path.write_bytes(b'use mono.core.fs\r\n'
                     b'[result<string>]read() // config\r\n'
                     b'|   return fs.readFile("config.toml")\r\n'
                     b'[i32]main()\r\n'
                     b'|   result<string> cfg = read()\r\n'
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
