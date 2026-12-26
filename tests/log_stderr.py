"""mono.log writes to stderr only and adds nothing from the arguments or the environment."""
from pathlib import Path
import os
import re
import subprocess
import sys
import tempfile

ms = str(Path(sys.argv[1]).resolve())
SOURCE = """use mono.log
[i32]main()
|   log.Logger logger = log.create()
|   logger.debug("hidden")
|   logger.with({"id": "7"}).error("two\\nlines", {"n": "1"})
|   echo("output")
|   return 0
"""
LINE = r'time=\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d\.\d{3}Z level=ERROR msg="two\\nlines" id=7 n=1\n'

with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "app.ms"
    path.write_text(SOURCE, encoding="utf-8")
    env = {**os.environ, "LOG_LEVEL": "debug", "SECRET": "secret-env"}
    for flags in ([], ["--offOptimization"]):
        binary = str(Path(tmp) / "app")
        subprocess.run([ms, *flags, "--compile", binary, str(path)], check=True, capture_output=True, timeout=60)
        for command, out in (([binary, "secret-arg"], "output\n"),
                             ([ms, *flags, "run", str(path), "secret-arg"], "output\n[main exited with code 0]\n")):
            result = subprocess.run(command, capture_output=True, text=True, env=env, timeout=60)
            assert result.returncode == 0 and result.stdout == out, (command, result)
            assert re.fullmatch(LINE, result.stderr), (command, result.stderr)
print("ok")
