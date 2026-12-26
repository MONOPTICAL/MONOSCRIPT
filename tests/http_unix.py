"""Request.unixSocket of mono.net.http against a server on a Unix socket. A TCP server at the host of the URL must stay unused."""
from http.server import BaseHTTPRequestHandler, HTTPServer
import os
from pathlib import Path
import socketserver
import subprocess
import sys
import tempfile
import threading


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *args):
        pass

    def handle(self):
        try:
            super().handle()
        except OSError:
            pass  # The client was canceled or timed out.

    def reply(self, body=b"", status=200, **headers):
        self.send_response(status)
        for name, value in headers.items():
            self.send_header(name, value)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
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

    def answer(self):
        body = self.body()
        if self.path == "/_ping":
            self.reply(b"OK")
        elif self.path.startswith("/echo"):
            self.reply(f"{self.command} {self.path} {self.headers['Host']} ".encode() + body)
        elif self.path == "/redirect":
            self.reply(status=302, Location="/_ping")
        elif self.path == "/big":
            self.reply(b"x" * 100000)
        elif self.path == "/half":
            self.send_response(200)
            self.send_header("Content-Length", "10")
            self.end_headers()
            self.wfile.write(b"half")
            self.server.stopping.wait(30)
            self.close_connection = True
        elif self.path == "/stall":
            self.server.stopping.wait(30)
            self.close_connection = True
        else:
            self.reply(b"unknown path", 404)

    do_GET = do_POST = answer


class UnixServer(socketserver.ThreadingMixIn, socketserver.UnixStreamServer):
    daemon_threads = True


class Untouched(HTTPServer):
    connections = 0

    def get_request(self):
        self.connections += 1
        return super().get_request()


ms = Path(sys.argv[1]).resolve()
source = Path(__file__).resolve().with_name("http_unix.ms")
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    server = UnixServer(str(root / "http.sock"), Handler)
    server.stopping = threading.Event()
    tcp = Untouched(("127.0.0.1", 0), Handler)
    for one in (server, tcp):
        threading.Thread(target=one.serve_forever, daemon=True).start()
    (root / "file").touch()
    binary = root / "client"
    subprocess.run([ms, "--compile", binary, source], check=True, cwd=root, timeout=60, stdout=subprocess.DEVNULL)
    failed = False
    for name, command in {"JIT": [ms, "run", source], "native": [binary]}.items():
        process = subprocess.Popen([*command, root, f"127.0.0.1:{tcp.server_port}"], cwd=root, text=True,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        try:
            output = process.communicate(timeout=60)[0]
        except subprocess.TimeoutExpired:
            process.kill()
            output = "timed out\n" + process.communicate()[0]
        good = process.returncode == 0 and "ok" in output.split("\n")
        failed |= not good
        print("passed" if good else f"FAILED {output}", name, flush=True)
    if tcp.connections:
        failed = True
        print(f"FAILED {tcp.connections} connections over TCP")
    server.stopping.set()
    sys.exit(failed)
