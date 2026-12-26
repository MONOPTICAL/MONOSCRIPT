"""Every public declaration of the standard library has an English comment right above it: the VS Code plugin shows it."""
from pathlib import Path
import re
import sys

STD = Path(__file__).resolve().parent.parent / "mono" / "std"
DECLARATION = re.compile(r"((?:\| *)*)\[(.+?)\]\s*([A-Za-z_]\w*|operator\S+?)(?:<[^>]*>)?(\(.*)?$")
COMMENT = re.compile(r"(?:\| *)*//(.*)")

problems, total = [], 0
for path in sorted(STD.rglob("*.ms")):
    inside = path.relative_to(STD).parts
    if inside[0] in ("_test", "sys") or path.name.startswith("."): continue  # test modules, bindings to the system
    lines = path.read_text(encoding="utf-8").split("\n")
    extern = None  # depth of the open [extern] block: C functions have their own manuals
    for number, line in enumerate(lines):
        depth = len(re.match(r"[| ]*", line)[0].replace(" ", ""))
        if extern is not None and line.strip("| ") and depth <= extern: extern = None
        found = DECLARATION.match(line)
        if not found or extern is not None: continue
        kind, name = found[2], found[3]
        if kind == "extern":
            extern = depth
            continue
        if "@private" in line or (kind not in ("namespace", "struct", "enum") and not found[4]): continue
        total += 1
        doc, above = [], number
        while above > 0 and (comment := COMMENT.match(lines[above - 1])):
            doc.append(comment[1])
            above -= 1
        text = " ".join(doc).strip()
        if not text or re.search("[А-Яа-яЁё]", text):
            problems.append(f"{path.relative_to(STD.parent.parent)}:{number + 1}: {name} needs an English comment above it")

print("\n".join(problems) or f"{total} declarations documented")
sys.exit(bool(problems) or total < 500)
