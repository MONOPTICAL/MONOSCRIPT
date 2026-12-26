"""os.env of mono.core.os: a missing variable, an empty one and an unreadable one differ, in JIT and native programs."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ms = Path(sys.argv[1]).resolve()
SOURCE = """use mono.core.os
[i32]main()
|   array<string> names = ["MS_ABSENT", "MS_EMPTY", "MS_TEXT", "MS_LONG", "MS_BROKEN", "", "A=B"]
|   for name in names
|   |   match os.env(name)
|   |   |   err(e): echo("error " + e.code)
|   |   |   ok(v)
|   |   |   |   if v.hasValue(): echo("[" + v.unwrap() + "]")
|   |   |   |   else: echo("unset")
|   return 0
"""
env = {**os.environ, "MS_EMPTY": "", "MS_TEXT": "привет, a=b", "MS_LONG": "я" * 3000}
env.pop("MS_ABSENT", None)
expected = ["unset", "[]", "[привет, a=b]", "[" + "я" * 3000 + "]", "unset", "error 1", "error 1"]
if os.name == "posix":  # Windows keeps UTF-16 and Python cannot put broken text there
    env["MS_BROKEN"] = os.fsdecode(b"a\xff")
    expected[4] = "error 2"

with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
    source, binary = Path(tmp) / "env.ms", Path(tmp) / ("env.exe" if os.name == "nt" else "env")
    source.write_text(SOURCE, encoding="utf-8")
    subprocess.run([ms, "--compile", binary, source], check=True, timeout=60, stdout=subprocess.DEVNULL)
    for kind, command in {"JIT": [ms, "run", source], "native": [binary]}.items():
        result = subprocess.run(command, env=env, capture_output=True, timeout=60)
        lines = result.stdout.decode("utf-8").splitlines()
        assert result.returncode == 0 and lines[:len(expected)] == expected, (kind, result)
        print("passed", kind)
