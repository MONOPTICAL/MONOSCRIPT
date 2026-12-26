"""Methods, streams, limits, redirects and cancellation of mono.net.http against Python's server."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time

sys.path.insert(0, str(Path(__file__).resolve().parent))  # python -I leaves it out
from http_certificate import tls

PATTERN = bytes(i % 251 for i in range(251 * 256))


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *args):
        pass

    def handle(self):
        try:
            super().handle()
        except OSError:
            pass  # The client stopped at a limit, or was canceled.

    def reply(self, body=b"", status=200, **headers):
        self.send_response(status)
        for name, value in headers.items():
            self.send_header(name, value)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def body(self):
        if self.headers.get("Transfer-Encoding") != "chunked":
            return self.rfile.read(int(self.headers.get("Content-Length", 0)))
        data = b""
        while size := int(self.rfile.readline(), 16):
            data += self.rfile.read(size)
            self.rfile.readline()
        self.rfile.readline()
        return data

    def chunk(self, data):
        self.wfile.write(b"%x\r\n%s\r\n" % (len(data), data))

    def answer(self):
        path, body = self.path, self.body()
        if path == "/echo":
            kind = self.headers.get("Content-Type", "-")
            self.reply(f"{self.command} {kind} ".encode() + body)
        elif path == "/count":
            self.reply(f"{self.headers.get('Content-Length', 'chunked')} {len(body)}".encode())
        elif path == "/sized":
            self.reply(b"x" * 9437184)
        elif path == "/cookies":
            self.send_response(200)
            self.send_header("Set-Cookie", "a=1")
            self.send_header("Set-Cookie", "b=2")
            self.send_header("Content-Length", "0")
            self.end_headers()
        elif path == "/pattern":
            self.send_response(200)
            self.send_header("Transfer-Encoding", "chunked")
            self.end_headers()
            left = 20000000
            while left:
                part = PATTERN[:left]
                self.chunk(part)
                left -= len(part)
            self.wfile.write(b"0\r\nX-End: done\r\n\r\n")
        elif path in ("/broken", "/half"):
            self.send_response(200)
            self.send_header("Content-Length", "10")
            self.end_headers()
            self.wfile.write(b"half")
            if path == "/half":
                self.server.stopping.wait(10)
            self.close_connection = True
        elif path == "/drip":
            self.send_response(200)
            self.send_header("Content-Length", "12")
            self.end_headers()
            for _ in range(12):
                self.wfile.write(b"x")
                time.sleep(0.1)
        elif path == "/stall":
            self.server.stopping.wait(10)
            self.close_connection = True
        elif path.startswith("/code/"):
            self.reply(b"page", int(path[6:]), Location="/echo")
        elif path in ("/to/echo", "/loop"):
            self.reply(status=302, Location=path)
        elif path == "/a/b/relative":
            self.reply(status=302, Location="../show?x=1#part")
        elif path == "/ca.crl":
            self.reply(self.server.crl, **{"Content-Type": "application/pkix-crl"})
        elif path == "/show-other":
            self.reply(status=302, Location=self.server.other + "/show")
        elif path == "/to-file":
            self.reply(status=302, Location="file:///etc/passwd")
        elif path.split("?")[0].endswith("/show"):
            self.reply(" ".join(str(self.headers.get(n)) for n in ("Authorization", "Cookie", "X-Plain")).encode())
        else:
            self.reply(b"unknown path", 404)

    do_GET = do_HEAD = do_POST = do_PUT = do_PATCH = do_DELETE = do_OPTIONS = answer


def start(context=None):
    http = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    if context:
        http.socket = context.wrap_socket(http.socket, server_side=True)
    http.stopping = threading.Event()
    threading.Thread(target=http.serve_forever, daemon=True).start()
    return http


ms = Path(sys.argv[1]).resolve()
source = Path(__file__).resolve().with_name("http_features.ms")
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
    root = Path(tmp)
    plain, other = start(), start()
    secure = start(tls(root, plain))
    servers = [plain, other, secure]
    urls = [f"http://127.0.0.1:{plain.server_port}", f"http://127.0.0.1:{other.server_port}",
            f"https://localhost:{secure.server_port}"]
    for http in servers:
        http.other = urls[1]
    binary = root / ("client.exe" if os.name == "nt" else "client")
    subprocess.run([ms, "--compile", binary, source], check=True, cwd=root, timeout=60, stdout=subprocess.DEVNULL)
    env = dict(os.environ, SSL_CERT_FILE=str(root / "ca.pem"))
    commands = {"JIT": [ms, "run", source], "native": [binary]}
    started = {name: subprocess.Popen([*command, *urls], env=env, cwd=root, text=True, stdout=subprocess.PIPE,
                                      stderr=subprocess.STDOUT) for name, command in commands.items()}
    failed = False
    for name, process in started.items():
        try:
            output = process.communicate(timeout=60)[0]
        except subprocess.TimeoutExpired:
            process.kill()
            output = "timed out\n" + process.communicate()[0]
        good = process.returncode == 0 and "ok" in output.split("\n")
        failed |= not good
        print("passed" if good else f"FAILED {output}", name, flush=True)
    for http in servers:
        http.stopping.set()
    sys.exit(failed)
