#!/usr/bin/env python3
"""fs.writeFile replaces a file as a whole: an interrupted write keeps the old one, links and permissions survive."""
import os
import pathlib
import resource
import signal
import stat
import subprocess
import sys
import tempfile
import threading

compiler = str(pathlib.Path(sys.argv[1]).resolve())
SOURCE = '''use
|> mono.core.bytes
|> mono.core.fs
|> mono.core.os

[i32]main()
|   args ^= os.args()
|   i32 size = toInt(args[1])? else: return 2
|   string text = "n"
|   while len(text) < size
|   |   text += text
|   text = substr(text, 0, size)
|   bytes data = bytes()
|   data.fromString(text)
|   fs.writeFile(args[0], text)? else: echo("" + error.code); return 1
|   fs.writeBytes(args[0], data)? else: echo("" + error.code); return 1
|   return 0
'''

with tempfile.TemporaryDirectory(prefix="ms write ") as directory:
    root = pathlib.Path(directory)
    source = root / "w.ms"
    source.write_text(SOURCE)
    binary = root / "w"
    built = subprocess.run([compiler, "--compile", str(binary), str(source)], capture_output=True, text=True, timeout=60)
    assert built.returncode == 0, built
    work = root / "work"
    work.mkdir()

    def write(path, size=5, **kwargs):
        return subprocess.run([str(binary), str(path), str(size)], capture_output=True, text=True, timeout=30, cwd=work, **kwargs)

    def clean(result, code=0):
        assert result.returncode == code, result
        left = [name for name in os.listdir(work) if name.endswith(".tmp")]
        assert not left, left

    # Новый файл: обычные права с учётом umask
    clean(write("new", preexec_fn=lambda: os.umask(0o027)))
    assert (work / "new").read_text() == "nnnnn" and stat.S_IMODE((work / "new").stat().st_mode) == 0o640
    # Права старого файла остаются
    (work / "new").chmod(0o751)
    clean(write("new", 3))
    assert (work / "new").read_text() == "nnn" and stat.S_IMODE((work / "new").stat().st_mode) == 0o751

    # Место кончилось посреди записи: старый файл цел
    def limited():
        signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
        resource.setrlimit(resource.RLIMIT_FSIZE, (1000, 1000))
    failed = write("new", 5000, preexec_fn=limited, restore_signals=False)
    clean(failed, 1)
    assert (work / "new").read_text() == "nnn", (work / "new").stat()

    # Ссылка остаётся ссылкой, меняется её цель. Ссылка в никуда создаёт цель
    (work / "sub").mkdir()
    (work / "sub" / "target").write_text("old")
    (work / "link").symlink_to("sub/target")
    (work / "dangling").symlink_to("sub/created")
    clean(write("link"))
    clean(write("dangling"))
    assert (work / "link").is_symlink() and (work / "sub" / "target").read_text() == "nnnnn"
    assert (work / "dangling").is_symlink() and (work / "sub" / "created").read_text() == "nnnnn"
    assert sorted(os.listdir(work / "sub")) == ["created", "target"]

    # Обе жёсткие ссылки видят новые данные
    (work / "one").write_text("old")
    os.link(work / "one", work / "two")
    clean(write("one"))
    assert (work / "two").read_text() == "nnnnn"

    # Устройство остаётся устройством, каталог и отсутствующая папка это ошибки
    clean(write("/dev/null"))
    assert write("sub", 5).stdout == "11\n" and write("missing/file").stdout == "3\n" and write("").returncode == 1
    if os.geteuid() != 0:
        (work / "readonly").write_text("old")
        (work / "readonly").chmod(0o444)
        denied = write("readonly")
        clean(denied, 1)
        assert denied.stdout == "4\n" and (work / "readonly").read_text() == "old", denied
        # В папке нельзя создавать файлы, но сам файл доступен
        (work / "sub").chmod(0o555)
        try:
            clean(write("sub/target", 7))
            assert (work / "sub" / "target").read_text() == "n" * 7
        finally:
            (work / "sub").chmod(0o755)

    # Читатель никогда не видит половину файла
    big = 3_000_000
    clean(write("big", big))
    stop, wrong = threading.Event(), []

    def reader():
        while not stop.is_set():
            size = len((work / "big").read_bytes())
            if size != big: wrong.append(size)
    thread = threading.Thread(target=reader)
    thread.start()
    try:
        for _ in range(20): clean(write("big", big))
    finally:
        stop.set()
        thread.join()
    assert not wrong, wrong[:5]
print("Whole-file writes passed")
