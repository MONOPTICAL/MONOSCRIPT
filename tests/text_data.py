"""Compare mono.text, mono.encoding and mono.csv with the same operations in Python."""
import base64
import csv
import json
import os
from pathlib import Path
import random
import shutil
import subprocess
import sys
import tempfile
import unicodedata

ms = str(Path(sys.argv[1]).resolve())
source = Path(__file__).resolve().with_name("text_data.ms")
rng = random.Random(20261226)

# Python has older tables than utf8proc. Assigned characters keep their normalization in later versions, new ones are skipped.
# Zero cannot be in a string, and line feed separates the characters here
points = [chr(n) for n in range(1, 0x110000) if n != 10 and unicodedata.category(chr(n)) not in ("Cn", "Cs", "Co")]

samples = [b"", b"\xf0\x9f\x98\x80", b"\xed\xa0\x80", b"\xc0\x80", b"\xf4\x90\x80\x80", b"\xe2\x82", b"\xff"]
for _ in range(1500):
    text = "".join(chr(rng.choice([rng.randint(1, 127), rng.randint(128, 0x7FF), rng.randint(0x800, 0xD7FF),
                                   rng.randint(0x10000, 0x10FFFF)])) for _ in range(rng.randint(0, 6)))
    data = bytearray(text.encode())
    if data and rng.random() < 0.5:  # break it
        where = rng.randrange(len(data))
        if rng.random() < 0.5: data[where] = rng.randint(1, 255)
        else: del data[where]
    samples.append(bytes(data))


def valid(data):
    try: return bool(data.decode()) or True
    except UnicodeDecodeError: return False


pieces = ["a", "é", ",", '"', "\n", "\r", "\r\n", " ", ";", "", "long text"]
rows = [["".join(rng.choices(pieces, k=rng.randint(0, 4))) for _ in range(rng.randint(1, 5))] for _ in range(800)]

with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
    tmp = Path(tmp)
    (tmp / "points.txt").write_bytes("\n".join(points).encode())
    (tmp / "bytes.txt").write_text("\n".join(data.hex() for data in samples), newline="")
    with open(tmp / "table.csv", "w", newline="", encoding="utf-8") as file:
        for row in rows:  # Python before 3.13 leaves "\r" without quotes, and the record would end there
            quoting = csv.QUOTE_ALL if any("\r" in field for field in row) else csv.QUOTE_MINIMAL
            csv.writer(file, lineterminator=rng.choice(["\n", "\r\n"]), quoting=quoting).writerow(row)
    shutil.copy(source, tmp / "main.ms")
    done = subprocess.run([ms, "run", "main.ms"], cwd=tmp, capture_output=True, text=True, timeout=100)
    assert done.returncode == 0, (done.stdout, done.stderr)

    def check(name, expected, skip=lambda got, want: False):
        got = (tmp / name).read_bytes().decode().split("\n")
        assert len(got) == len(points), (name, len(got))
        bad = [(hex(ord(c)), g, w) for c, g in zip(points, got) if g != (w := expected(c)) and not skip(g, w)]
        assert not bad, (name, len(bad), bad[:10])

    # Old letters can get a pair in a later version. lower and upper give one character for one, Python can give several ("ß" -> "SS")
    newer = lambda got, want: any(unicodedata.category(c) == "Cn" for c in got)
    one = lambda got, want: len(want) != 1 and len(got) == 1 or newer(got, want)
    check("lower", str.lower, one)
    check("upper", str.upper, one)
    check("fold", str.casefold, newer)
    for form in ("NFC", "NFD", "NFKC", "NFKD"):
        check(form.lower(), lambda c, form=form: unicodedata.normalize(form, c))

    assert (tmp / "decoded").read_text() == "".join("01"[valid(data)] for data in samples)
    want = "".join(base64.b64encode(d).decode() + " " + base64.urlsafe_b64encode(d).decode().rstrip("=") + "\n" for d in samples)
    assert (tmp / "base").read_text() == want

    assert json.loads((tmp / "table.json").read_bytes()) == rows
    with open(tmp / "again.csv", newline="", encoding="utf-8") as file:
        assert list(csv.reader(file)) == rows
print(done.stdout.splitlines()[0], "against", unicodedata.unidata_version, "in Python,", len(points), "characters")
