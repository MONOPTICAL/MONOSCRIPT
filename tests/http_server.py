"""mono.net.httpserver against raw sockets: parsing, limits, slow and broken clients, concurrency, shutdown."""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import random
import socket
import subprocess
import sys
import tempfile
import time

PATTERN = bytes(i % 251 for i in range(251 * 256)) * 300
HOST = b"Host: test\r\n"


class Server:
    def __init__(self, command, address="127.0.0.1", patience=5000):
        self.address = address
        self.process = subprocess.Popen([*command, address, str(patience)], stdout=subprocess.PIPE,
                                        stderr=subprocess.PIPE, text=True)
        line = self.process.stderr.readline()
        assert line.strip().isdigit(), (line, self.process.stderr.read())
        self.port = int(line)

    def connect(self):
        peer = socket.create_connection((self.address, self.port), timeout=10)
        peer.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        return peer

    def talk(self, *parts, pause=0.0):
        """Everything the server says until it closes the connection."""
        with self.connect() as peer:
            for part in parts:
                try:
                    peer.sendall(part)
                except OSError:
                    break
                if pause:
                    time.sleep(pause)
            return everything(peer)

    def stop(self):
        assert b"stopping" in self.talk(get("/stop"))
        out, log = self.process.communicate(timeout=15)
        assert self.process.returncode == 0, (self.process.returncode, out, log)
        return out.split("\n")[0], log


def everything(peer):
    data = []
    while True:
        try:
            data.append(peer.recv(65536))
        except (ConnectionResetError, ConnectionAbortedError):  # Windows has two codes for it
            data.append(b"<reset>")
        if data[-1] in (b"", b"<reset>"):
            return b"".join(data)


def get(path, extra=b"", version=b"1.1", method=b"GET"):
    return b"%s %s HTTP/%s\r\n" % (method, path.encode(), version) + HOST + extra + b"\r\n"


def post(path, body, extra=b""):
    return get(path, b"Content-Length: %d\r\n" % len(body) + extra, method=b"POST") + body


LAST = b"Connection: close\r\n"


def split(data, silent=()):
    """Raw answers -> [(status, {header: value}, body)]. silent: numbers of the answers to HEAD."""
    answers = []
    while data:
        head, data = data.split(b"\r\n\r\n", 1)
        first, *lines = head.decode().split("\r\n")
        status = int(first.split()[1])
        headers = {name.lower(): value for name, value in (line.split(": ", 1) for line in lines)}
        body = b""
        if status == 100 or status in (204, 304) or len(answers) in silent:
            pass
        elif headers.get("transfer-encoding") == "chunked":
            while True:
                size, data = data.split(b"\r\n", 1)
                n = int(size, 16)
                body += data[:n]
                assert data[n:n + 2] == b"\r\n", data[:80]
                data = data[n + 2:]
                if not n:
                    break
        elif "content-length" in headers:
            n = int(headers["content-length"])
            body, data = data[:n], data[n:]
            assert len(body) == n, (n, body)
        else:
            body, data = data, b""
        answers.append((status, headers, body))
    return answers


def one(data):
    answers = split(data)
    assert len(answers) == 1, data[:500]
    return answers[0]


def parsing(server):
    stream = (get("/") + post("/echo", b"hello") + get("/", method=b"HEAD")
              + get("/echo", b"Transfer-Encoding: chunked\r\nTrailer: X-End\r\n", method=b"PUT")
              + b"3;ext=1\r\nabc\r\nA\r\n0123456789\r\n0\r\nX-End: 1\r\n\r\n"
              + get("/items/a%20b?tag=1&tag=%D0%B6", b"X-Seen: 1\r\nx-seen: 2\r\n")
              + b"\r\n" + get("/files/a/b%2Bc", LAST))
    expected = [b"root", b"hello", b"", b"abc0123456789", "a b 2 2 1 ж".encode(), b"a/b+c"]
    rng = random.Random(1)

    def cuts(places):
        places = [0, *sorted(places), len(stream)]
        return [stream[a:b] for a, b in zip(places, places[1:])]

    # Any cut of the input gives the same answers. One byte at a time covers every border
    tries = [cuts([]), cuts(range(1, len(stream)))]
    tries += [cuts(rng.sample(range(1, len(stream)), rng.randint(1, 6))) for _ in range(40)]
    tries += [cuts([n]) for n in range(1, len(stream), 7)]
    with ThreadPoolExecutor(2) as pool:
        for parts, data in zip(tries, pool.map(lambda parts: server.talk(*parts), tries)):
            answers = split(data, silent=[2])
            assert [body for _, _, body in answers] == expected, (parts, data)
            assert all(status == 200 for status, _, _ in answers), data
    assert answers[2][1]["content-length"] == "4" and answers[1][1]["x-method"] == "POST"
    assert "connection" not in answers[0][1] and answers[-1][1]["connection"] == "close"
    assert time.strptime(answers[0][1]["date"], "%a, %d %b %Y %H:%M:%S GMT")


def refusals(server):
    chunked = b"Transfer-Encoding: chunked\r\n"
    cases = {
        400: [b"nonsense\r\n\r\n", b"GET / HTTP/1.1\r\n\r\n", get("/", HOST), get("/", b"Bad Name: 1\r\n"),
              get("/", b"X: a\x01b\r\n"), get("/", b"X: a\0b\r\n"), b"GET / HTTP/1.1\nHost: a\n\n",
              # Two lengths are how one request hides inside another
              get("/echo", b"Content-Length: 5\r\n" + chunked, method=b"POST") + b"0\r\n\r\n",
              get("/echo", chunked + b"Content-Length: 5\r\n", method=b"POST") + b"0\r\n\r\n",
              get("/echo", b"Content-Length: 1\r\nContent-Length: 2\r\n", method=b"POST") + b"ab",
              get("/echo", b"Content-Length: -1\r\n", method=b"POST"),
              get("/echo", b"Content-Length: +1\r\n", method=b"POST") + b"a",
              get("/echo", b"Transfer-Encoding: gzip\r\n", method=b"POST"),
              get("/echo", b"Transfer-Encoding: xchunked\r\n", method=b"POST") + b"0\r\n\r\n",
              get("/echo", chunked, version=b"1.0", method=b"POST") + b"0\r\n\r\n",
              get("/echo", chunked, method=b"POST") + b"zz\r\n",
              get("/echo", chunked, method=b"POST") + b"1\r\nabc\r\n",
              post("/echo", b"\xff"), get("/files/../x"), get("/files/%2e%2e/x"), get("/files/%zz"),
              get("ftp://a/"), get("/items/a?tag=%zz")],
        404: [get("/nope"), get("/items"), get("/items/"), get("/items/a/b"), get("//"), get("*", method=b"OPTIONS"),
              get("/files/a%2f..%2fb")],
        405: [get("/echo"), get("/", method=b"DELETE")],
        413: [get("/echo", b"Content-Length: 100001\r\n", method=b"POST"),
              get("/echo", b"Content-Length: 18446744073709551615\r\n", method=b"POST"),
              get("/echo", b"Content-Length: 100001\r\nExpect: 100-continue\r\n", method=b"POST"),
              post("/echo", b"x" * 300000),
              get("/echo", chunked, method=b"POST") + b"186A1\r\n" + b"x" * 100001 + b"\r\n0\r\n\r\n"],
        417: [get("/echo", b"Expect: magic\r\nContent-Length: 1\r\n", method=b"POST")],
        431: [get("/", b"X: " + b"x" * 2000 + b"\r\n"), get("/" + "x" * 3000), get("/", b"X: 1\r\n" * 400),
              get("/echo", chunked, method=b"POST") + b"1;" + b"x" * 3000 + b"\r\na\r\n0\r\n\r\n",
              get("/echo", chunked, method=b"POST") + b"0\r\nX: " + b"x" * 3000 + b"\r\n\r\n"],
        501: [get("a:1", method=b"CONNECT")],
        505: [b"GET / HTTP/3.0\r\nHost: a\r\n\r\n", b"PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n"],
    }
    # Exactly at the limits is fine
    size = 2000 - len(get("/", b"X: \r\n" + LAST))
    assert one(server.talk(get("/", b"X: " + b"x" * size + b"\r\n" + LAST)))[0] == 200
    assert one(server.talk(get("/", b"X: " + b"x" * (size + 1) + b"\r\n" + LAST)))[0] == 431
    assert len(one(server.talk(post("/echo", b"x" * 100000, LAST)))[2]) == 100000

    def check(case):
        status, data = case
        # Valid requests get a second one that closes the connection: a refused one must not reach it
        answers = split(server.talk(data + (get("/", LAST) if status in (404, 405) else b"")))
        assert answers[0][0] == status, (status, data[:200], answers)
        assert len(answers) == (2 if status in (404, 405) else 1), (data[:200], answers)
        return answers[0]

    # A server with all four tasks taken closes after each answer, so requests that keep the connection go one by one
    kept = [(status, data) for status in (404, 405) for data in cases.pop(status)]
    answers = [check(case) for case in kept]
    with ThreadPoolExecutor(2) as pool:
        list(pool.map(check, [(status, data) for status, group in cases.items() for data in group]))
    allowed = [answer[1]["allow"] for (status, _), answer in zip(kept, answers) if status == 405]
    assert allowed == ["POST, PUT", "GET, HEAD"], allowed


def versions(server):
    status, headers, body = one(server.talk(get("/", version=b"1.0")))
    assert (status, body, headers["connection"]) == (200, b"root", "close")
    answers = split(server.talk(get("/", b"Connection: keep-alive\r\n", version=b"1.0") + get("/", version=b"1.0")))
    assert [a[2] for a in answers] == [b"root"] * 2 and answers[0][1]["connection"] == "keep-alive"
    assert one(server.talk(b"GET / HTTP/1.0\r\n\r\n"))[0] == 200
    # No chunks for HTTP/1.0: the end of the connection is the end of the body
    _, headers, body = one(server.talk(get("/pattern", version=b"1.0")))
    assert "transfer-encoding" not in headers and body == PATTERN
    assert one(server.talk(get("http://test/items/7?tag=x", LAST)))[2] == b"7 1 0 x"
    # The offer to switch is ignored, and the connection still speaks HTTP/1.1
    upgrade = get("/", b"Connection: Upgrade\r\nUpgrade: h2c\r\n")
    assert [a[0] for a in split(server.talk(upgrade + get("/", LAST)))] == [200, 200]
    for code in (204, 304):
        first, second = split(server.talk(get(f"/status/{code}") + get("/", LAST)))
        assert first[0] == code and "content-length" not in first[1] and second[2] == b"root"
    head, last = split(server.talk(get("/pattern", method=b"HEAD") + get("/", LAST)), silent=[0])
    assert head[1]["transfer-encoding"] == "chunked" and last[2] == b"root"


def bodies(server):
    expect = b"Expect: 100-continue\r\nContent-Length: 5\r\n"
    with server.connect() as peer:
        peer.sendall(get("/echo", expect + LAST, method=b"POST"))
        assert peer.recv(100) == b"HTTP/1.1 100 Continue\r\n\r\n"
        peer.sendall(b"hello")
        assert one(everything(peer))[2] == b"hello"
    # Not invited, so the body never comes and the connection cannot go on
    _, headers, body = one(server.talk(get("/ignore", expect, method=b"POST")))
    assert body == b"ignored" and headers["connection"] == "close"
    # A small ignored body costs nothing, the rest of a large one closes the connection
    answers = split(server.talk(post("/ignore", b"x" * 100) + get("/", LAST)))
    assert [a[2] for a in answers] == [b"ignored", b"root"]
    assert one(server.talk(get("/ignore", b"Content-Length: 90000\r\n", method=b"POST") + b"x" * 10))[2] == b"ignored"
    assert one(server.talk(post("/both", PATTERN[:100000])))[2] == PATTERN[:100000]


def failures(server):
    for how in ("error", "panic", "header", "length", "status"):
        status, _, body = one(server.talk(get("/broken/" + how)))
        assert status == 500 and body == b"500 Internal Server Error\n", (how, body)
    for how in ("stream", "late"):
        data = server.talk(get("/broken/" + how))
        assert b"part" in data and not data.endswith(b"0\r\n\r\n"), data
    # Clients that leave at every stage
    for data in (b"", b"GET /", get("/echo", b"Content-Length: 50\r\n", method=b"POST") + b"x", get("/pattern")):
        for _ in range(8):
            with server.connect() as peer:
                peer.sendall(data)
                if data.startswith(b"GET /pattern"):
                    peer.recv(1000)
    assert one(server.talk(get("/", LAST)))[2] == b"root"


def slowness(server):
    def timed(*parts, pause=0.0):
        start = time.monotonic()
        data = server.talk(*parts, pause=pause)
        return data, time.monotonic() - start

    with ThreadPoolExecutor(3) as pool:
        idle = pool.submit(timed)
        kept = pool.submit(timed, get("/"))
        # Each byte arrives in time, the whole head does not
        head = pool.submit(timed, *[bytes([b]) for b in get("/")[:20]], pause=0.05)
        assert idle.result()[0] == b"" and 0.4 < idle.result()[1] < 2, idle.result()
        assert one(kept.result()[0])[2] == b"root" and 0.4 < kept.result()[1] < 2, kept.result()
        assert one(head.result()[0])[0] == 408, head.result()
        body = pool.submit(timed, get("/echo", b"Content-Length: 30\r\n", method=b"POST"), *[b"x"] * 20, pause=0.05)
        assert one(body.result()[0])[0] == 408, body.result()
    # Clients that read nothing occupy all four tasks, but not forever
    deaf = [server.connect() for _ in range(4)]
    for peer in deaf:
        peer.sendall(get("/pattern"))
    time.sleep(0.2)
    data, elapsed = timed(get("/", LAST))
    assert one(data)[2] == b"root" and 1 < elapsed < 4, elapsed
    for peer in deaf:
        peer.close()


def parallel(server):
    # Four tasks: eight slow requests take two rounds, not one and not eight
    start = time.monotonic()
    with ThreadPoolExecutor(8) as pool:
        answers = list(pool.map(lambda _: one(server.talk(get("/slow", LAST)))[2], range(8)))
    elapsed = time.monotonic() - start
    assert answers == [b"slow"] * 8 and 1.35 < elapsed < 2.6, elapsed
    # Connections that stay open without a request cannot take the last task
    kept = []
    for _ in range(4):
        peer = server.connect()
        peer.sendall(get("/"))
        assert b"root" in peer.recv(1000)
        kept.append(peer)
    start = time.monotonic()
    assert one(server.talk(get("/", LAST)))[2] == b"root"
    assert time.monotonic() - start < 0.3
    for peer in kept:
        peer.close()


def shutdown(command):
    server = Server(command)
    with server.connect() as idle, server.connect() as active:
        idle.sendall(get("/"))
        assert b"root" in idle.recv(1000)
        active.sendall(get("/slow"))
        time.sleep(0.2)
        start = time.monotonic()
        assert server.stop()[0] == "clean"
        assert time.monotonic() - start < 2
        assert everything(idle) == b""
        status, headers, body = one(everything(active))
        assert (status, body) == (200, b"slow"), body
    try:
        server.connect().close()
        raise AssertionError("still accepts connections")
    except ConnectionRefusedError:
        pass
    server = Server(command, patience=200)
    with server.connect() as active:
        active.sendall(get("/slow"))
        time.sleep(0.1)
        start = time.monotonic()
        assert server.stop()[0] == "interrupted 1 connections"
        assert time.monotonic() - start < 1
        assert everything(active) in (b"", b"<reset>")


def ipv6(command):
    try:
        with socket.socket(socket.AF_INET6) as probe:
            probe.bind(("::1", 0))
    except OSError:
        return print("skipped IPv6: this system has none")
    server = Server(command, "::1")
    assert one(server.talk(get("/", LAST)))[2] == b"root"
    assert server.stop()[0] == "clean"
    server = Server(command, "::")
    for server.address in ("::1", "127.0.0.1"):
        assert one(server.talk(get("/", LAST)))[2] == b"root"
    assert server.stop()[0] == "clean"


def suite(name, command):
    server = Server(command)
    try:
        for part in (parsing, refusals, versions, bodies, failures, slowness, parallel):
            start = time.monotonic()
            part(server)
            time.sleep(0.2)  # The server notices that the last clients have left
            print(f"passed {name} {part.__name__} {time.monotonic() - start:.1f}s", flush=True)
        outcome, log = server.stop()
        assert outcome == "clean", outcome
        lines = log.splitlines()
        assert len(lines) == 7 and all("handler failed" in line for line in lines), log
        assert "secret reason" in lines[0] and "path=/broken/error" in lines[0], lines[0]
        shutdown(command)
        ipv6(command)
        print(f"passed {name} shutdown, IPv6", flush=True)
    finally:
        server.process.kill()


ms = Path(sys.argv[1]).resolve()
source = Path(__file__).resolve().with_name("http_server.ms")
# Windows cannot delete a program that still runs, and that error must not hide the real one
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
    binary = Path(tmp) / ("server.exe" if os.name == "nt" else "server")
    subprocess.run([ms, "--compile", binary, source], check=True, timeout=60, stdout=subprocess.DEVNULL)
    with ThreadPoolExecutor(2) as pool:
        for done in [pool.submit(suite, "JIT", [ms, "run", source]), pool.submit(suite, "native", [binary])]:
            done.result()
