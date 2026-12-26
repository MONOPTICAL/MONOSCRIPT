"""Что --verify-strict ловит, а что нет. Каждая проба это маленькая программа в probes/<раздел>/, первая строка говорит, чего ждать:

// ошибка                strict обязан отклонить
// ошибка, strict молчит  известная дыра: программа ломается, а strict её пропускает
// верно                 strict обязан принять
// верно, зря отклоняет  известная ложная тревога
// верно, как повезёт     Z3 то успевает за свои 100 мс, то нет: прогон не падает ни так, ни так

Прогон падает, если поведение разошлось с пометкой в любую сторону. Закрыл дыру: убери пометку.
Ложное «доказано» это провал всегда, даже если strict отклонил программу из-за другого места.
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import subprocess
import sys

sys.stdout.reconfigure(encoding="utf-8")  # В Windows вывод в файл идёт в cp1252, русские буквы туда не лезут
ms = str(Path(sys.argv[1]).resolve())
root = Path(__file__).resolve().parent / "probes"
marks = {"ошибка": (True, True), "ошибка, strict молчит": (True, False),
         "верно": (False, False), "верно, зря отклоняет": (False, True), "верно, как повезёт": (False, None)}


# Что пишет упавшая программа и как это место зовёт strict
crashes = {
    "out of bounds": "index bounds", "pop from": "pop bounds", "division by zero": "nonzero divisor",
    "integer overflow": "quotient range", "shift amount": "shift amount", "negative exponent": "nonnegative exponent",
    "float value out of range": "cast range",
    "key not found": "key presence", "result has no value": ".ok before", "Uninitialized late field": "late field",
    "changed during iteration": "unchanged during iteration",
}


def falsely_proven(path):
    """Программа упала ровно там, где анализатор написал Proven. strict кончает на первой ошибке, а --verify пишет обо всём."""
    log = subprocess.run([ms, "--verify", "--verbose", str(path)], capture_output=True, text=True, encoding="utf-8", timeout=60).stderr
    try:
        run = subprocess.run([ms, "run", str(path)], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=5)
    except subprocess.TimeoutExpired:
        return False
    crash = run.stdout + run.stderr
    broken = re.search(r"(requires|ensures) failed in (\S+)", crash)
    if broken:
        asked = re.findall(rf"(Proven|Unresolved|iolation)[^\n]*{broken[1]} in {re.escape(broken[2])}\n", log) # Мест может быть несколько
        return bool(asked) and set(asked) == {"Proven"}
    line = re.search(r" at line (\d+)", crash)
    if line and not any(theirs in crash for theirs in crashes): # Паника из самой программы: за неё мог отвечать и вызывающий
        asked = re.findall(r"(Proven|Unresolved|iolation|Caught)[^\n]*panic", log)
        return bool(asked) and set(asked) == {"Proven"}
    what = next((ours for theirs, ours in crashes.items() if theirs in crash), None)
    # На строке может быть два индекса, и второй strict как раз отклонил
    found = re.findall(rf"(Proven|Unresolved|iolation)[^\n]*{what}[^\n]*\n[^\n]*\.ms:{line[1]}:", log) if line and what else []
    return bool(found) and set(found) == {"Proven"}


def probe(path):
    mark = path.read_text(encoding="utf-8").split("\n", 1)[0].removeprefix("// ").strip()
    broken, expected = marks[mark]
    result = subprocess.run([ms, "--verify-strict", "--verbose", str(path)], capture_output=True, text=True, encoding="utf-8", timeout=60)
    log = result.stderr
    rejected = result.returncode != 0
    if rejected and not re.search(r"violation|Unresolved", log):
        raise AssertionError(f"{path}: это не вердикт MONOSAFE\n{log}")
    false_proof = broken and falsely_proven(path)
    return path, broken, rejected, expected, false_proof


with ThreadPoolExecutor() as pool:
    results = list(pool.map(probe, sorted(root.glob("*/*.ms"))))
assert results, "проб нет"
# Z3 получает 100 мс на вопрос, и под нагрузкой ему их не хватает: верную программу перепроверяем в одиночку
for i, r in enumerate(results):
    for _ in range(5):
        if r[1] or r[3] is None or r[2] == r[3]: break
        r = results[i] = probe(r[0])

print(f"{'раздел':<12}{'поймано':>9}{'молчит':>9}{'принято':>9}{'зря':>6}")
for section in sorted({r[0].parent.name for r in results}):
    rows = [(r[1], r[2]) for r in results if r[0].parent.name == section]
    print(f"{section:<12}{rows.count((True, True)):>9}{rows.count((True, False)):>9}{rows.count((False, False)):>9}{rows.count((False, True)):>6}")

for title, found in (
    ("ЛОЖНО ДОКАЗАНО: strict написал Proven, а программа падает на этом месте", [r for r in results if r[4]]),
    ("МОЛЧИТ: ошибка есть, strict её не видит", [r for r in results if r[1] and not r[2] and not r[4]]),
    ("ЗРЯ ОТКЛОНЯЕТ: программа верна", [r for r in results if not r[1] and r[2]]),
):
    print(f"\n{title} ({len(found)})")
    for r in found:
        print("  " + r[0].relative_to(root).as_posix())

wrong = [r for r in results if (r[3] is not None and r[2] != r[3]) or r[4]]
for path, broken, rejected, _, false_proof in wrong:
    better = broken == rejected and not false_proof
    print(f"\n{'СТАЛО ЛУЧШЕ, убери пометку' if better else 'СТАЛО ХУЖЕ'}: {path.relative_to(root).as_posix()}")
sys.exit(bool(wrong))
