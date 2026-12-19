"""Exercise MONOSAFE through the same CLI as an end user."""
from pathlib import Path
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
ms = str(Path(sys.argv[1]).resolve())


def check(name, expected, *flags, status=0):
    cmd = [ms, "--verify", *flags, str(here / (name + ".ms"))]
    result = subprocess.run(cmd, capture_output=True, text=True, timeout=30)
    if result.returncode != status or expected not in result.stderr:
        raise AssertionError((cmd, result.returncode, result.stdout, result.stderr))
    return result.stderr


help_text = subprocess.check_output([ms, "--help"], text=True)
assert "--verify-strict" in help_text and "MONOSAFE" in help_text
for name, count in {
    "proven": 2, "logic": 4, "divide": 3, "panic": 0, "unknown": 1,
    "callback": 1, "filter": 2,
    "method_valid": 3, "array": 2, "memory": 3, "array_ops": 9, "capacity": 5, "compare": 1,
    "heap": 2, "skip": 1, "while_empty": 0, "adjacent": 4, "substring": 3, "modular": 2,
}.items():
    check(name, f"{count} proven, 0 possible violations, 0 unknown", "--verify-strict")

for name, message in {
    "callback_violation": "requires in positive",
    "method_uncaught": "requires in take", "post": "ensures in bad", "minimum": "requires in divide",
    "violation": "requires in divide", "runtime": "requires in read",
    "loop": "requires in positive", "while": "requires in positive",
    "while_mutation": "requires in positive",
}.items():
    diagnostic = check(name, "Contract violation: " + message, "run", status=1)
    assert "-->" in diagnostic and "Contract at " in diagnostic and "Runtime Error" not in diagnostic

caught = check("method_caught", "Caught contract panic: requires in take", "--verify-strict", "--verbose", "test")
assert "0 possible violations, 0 unknown" in caught and "Proven: ensures in take" in caught
check("callback_unknown", "Unresolved: indirect call", "--verify-strict", status=1)
check("callback_mixed", "Possible violation of requires in positive", "--verify-strict", status=1)
check("filter_double", "Unresolved: push bounds", "--verify-strict", status=1)
check("method_dynamic", "Possible violation of requires in take", "--verify-strict", status=1)

# Only static analysis for invalid native operations.
for name, message in {
    "oversize": "memcpy", "offset": "memcpy", "overlap": "memcpy",
    "double_free": "free ownership", "freed": "memmove",
    "stale": "index bounds", "copy_invalid": "copyInto bounds",
}.items():
    check(name, "Safety violation: " + message, status=1)

check("overflow", "x=2147483647")
check("loop_effect", "Possible violation of index bounds")
check("overflow", "error: Possible violation", "--verify-strict", status=1)
check("dynamic", "1 unknown")
check("dynamic", "error: Unresolved", "--verify-strict", status=1)
check("dynamic", "Runtime Error: requires failed in read", "run", status=101)
check("substring", "Proven: memcpy", "--verbose", "run")
jit = check("memory", "data dependencies", "--verbose", "--timings", "run")
with tempfile.TemporaryDirectory() as tmp:
    output = Path(tmp) / ("checked.exe" if sys.platform == "win32" else "checked")
    aot = check("unsigned", "2 proven", "--timings", "--compile", str(output))
    subprocess.run([output], check=True, timeout=10)
    for log in (jit, aot):
        assert log.index("building control-flow graphs") < log.index("reachability and data flow")
        assert log.index("reachability and data flow") < log.index("Z3 contracts") < log.index("building LLVM IR")
