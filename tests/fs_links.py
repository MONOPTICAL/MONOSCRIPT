#!/usr/bin/env python3
"""Exercise links and recursion in an isolated directory with an outside sentinel."""
from pathlib import Path
import subprocess
import sys
import tempfile

compiler = Path(sys.argv[1]).resolve()
program = """use mono.core.fs, mono.tests

[result<void>]check()
|   assert(fs.isSymlink("tree/link/")?)
|   assert(fs.isSymlink("tree/dangling")?)
|   assert(fs.exists("tree/dangling")?)
|   array<string> items = fs.walk("tree")?
|   assert_eq(len(items), 2)
|   result<void> through = fs.removeAll("tree/link/keep")
|   assert(!through.ok)
|   fs.removeAll("tree/link/")?
|   fs.removeAll("tree")?
|   assert_eq(fs.readFile("outside/keep")?, "safe")
|   return ok()

[i32]main()
|   check()? else: echo(error.error); return 1
|   return 0
"""
with tempfile.TemporaryDirectory(prefix="ms-links-") as tmp:
    root = Path(tmp)
    source = root / "links.ms"
    source.write_text(program, encoding="utf-8")
    binary = root / ("links.exe" if sys.platform == "win32" else "links")
    subprocess.run([compiler, "--compile", binary, source], check=True, cwd=root)
    (root / "outside").mkdir()
    keep = root / "outside/keep"
    keep.write_text("safe", encoding="utf-8")
    for cmd in ([compiler, "run", source], [binary]):
        tree = root / "tree"
        tree.mkdir()
        (tree / "link").symlink_to(Path("..") / "outside", target_is_directory=True)
        (tree / "dangling").symlink_to(Path("..") / "absent")
        subprocess.run(cmd, cwd=root, check=True, timeout=30)
        assert not tree.exists() and keep.read_text(encoding="utf-8") == "safe"
print("Filesystem link tests passed")
