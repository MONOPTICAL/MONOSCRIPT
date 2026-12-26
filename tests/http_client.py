"""Loopback HTTP tests. Pass ms and optionally a precompiled http_client binary.

The two-argument install smoke needs no compiler or tools on the client PATH.
"""
from contextlib import contextmanager
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import ssl
import subprocess
import sys
import tempfile
import threading
import time

BAD_FIELDS = {
    "/bad-name": b"Bad Name: invalid",
    "/bad-control": b"X-Test: a\x01b",
    "/bad-del": b"X-Test: a\x7fb",
    "/bad-status": b"HTTP/Bad: value",
    "/bad-nul": b"X-Test: a\0b",
}


class Handler(BaseHTTPRequestHandler):
    def handle(self):
        try:
            super().handle()
        except (BrokenPipeError, ConnectionResetError):
            pass  # TLS peer rejected the certificate or stopped at a limit.

    def log_message(self, *args):
        pass

    def do_POST(self):
        self.server.paths.append(self.path)
        body = self.rfile.read(int(self.headers["Content-Length"]))
        if self.path == "/body-limit" and len(body) == 8388608 and body[-1] == 42:
            self.send_response(200)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if (self.path != "/echo" or self.headers.get_all("X-Test") != ["one", "two"]
                or body != b"A\0\xffB"):
            self.send_error(400)
            return
        self.send_response(201)
        self.send_header("X-Reply", "one")
        self.send_header("X-Reply", "two")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        self.server.paths.append(self.path)
        if self.path in BAD_FIELDS:
            self.wfile.write(b"HTTP/1.1 200 OK\r\nContent-Length: 2\r\n"
                             + BAD_FIELDS[self.path] + b"\r\n\r\nok")
            self.server.sent.append(self.path)
            return
        if self.path == "/fields":
            self.wfile.write(b"HTTP/1.1 200 OK\r\nX-Test: valid\r\nX-Empty:\r\nX-Tab: a\tb\r\n"
                             b"Transfer-Encoding: chunked\r\nTrailer: X-End\r\n\r\n"
                             b"2\r\nok\r\n0\r\nX-End: done\r\n\r\n")
            return
        if self.path == "/request-limit":
            if self.headers.get_all("X-Pad") != ["x" * 32759] * 2:
                self.send_error(400)
                return
        if self.path in ("/response-limit", "/response-over"):
            # Count the discarded interim fields as well as the final block.
            start = b"HTTP/1.1 103 Early Hints\r\nX-Early: "
            end = b"\r\n\r\nHTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n"
            limit = 65536 if self.path == "/response-limit" else 65537
            self.wfile.write(start + b"x" * (limit - len(start) - len(end)) + end + b"ok")
            return
        if self.path == "/ca.crl":
            self.send_response(200)
            self.send_header("Content-Type", "application/pkix-crl")
            self.end_headers()
            self.wfile.write(self.server.crl)
            return
        if self.path == "/drop":
            return
        if self.path == "/stall":
            self.server.stall_start = time.monotonic()
            self.server.stopping.wait(10)
            return
        self.send_response(int(self.path[1:]) if self.path[1:].isdigit() else 200)
        if self.path == "/302":
            self.send_header("Location", "/forbidden")
        if self.path == "/json":
            self.send_header("Content-Length", str(len(b'{"answer":42}')))
        if self.path == "/headers":
            for _ in range(17):
                self.send_header("X-Pad", "a" * 4096)
        self.end_headers()
        if self.path == "/large":
            for _ in range(129):
                self.wfile.write(b"x" * 65536)
        elif self.path == "/json":
            self.wfile.write(b'{"answer":42}')
        else:
            self.wfile.write(b"page")


def tls(root, plain):
    def openssl(*args):
        tool = Path(sys.executable).with_name("openssl.exe") if standalone and os.name == "nt" else "openssl"
        subprocess.run([tool, *args], cwd=root, check=True, timeout=30,
                       stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)

    key = ["-newkey", "rsa:2048", "-nodes", "-batch"]
    openssl("req", "-x509", *key, "-days", "1", "-subj", "/CN=HTTP test CA",
            "-addext", "basicConstraints=critical,CA:TRUE", "-keyout", "ca.key", "-out", "ca.pem")
    openssl("req", "-new", *key, "-subj", "/CN=localhost", "-keyout", "server.key", "-out", "server.csr")
    # Give Schannel a local revocation list so it can check the leaf normally.
    (root / "index").touch()
    (root / "ca.conf").write_text("[ca]\ndefault_ca=test\n[test]\ndatabase=index\n"
                                  "certificate=ca.pem\nprivate_key=ca.key\ndefault_md=sha256\n")
    openssl("ca", "-config", "ca.conf", "-gencrl", "-crldays", "1", "-out", "ca.crl")
    openssl("crl", "-in", "ca.crl", "-outform", "DER", "-out", "ca.der")
    plain.crl = (root / "ca.der").read_bytes()
    (root / "extensions").write_text("subjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\n"
                                      f"crlDistributionPoints=URI:http://127.0.0.1:{plain.server_port}/ca.crl\n")
    openssl("x509", "-req", "-in", "server.csr", "-CA", "ca.pem", "-CAkey", "ca.key",
            "-CAcreateserial", "-days", "1", "-extfile", "extensions", "-out", "server.pem")
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(root / "server.pem", root / "server.key")
    return context


@contextmanager
def server(context=None):
    with ThreadingHTTPServer(("127.0.0.1", 0), Handler) as http:
        if context:
            http.socket = context.wrap_socket(http.socket, server_side=True)
        http.paths = []
        http.sent = []
        http.stopping = threading.Event()
        thread = threading.Thread(target=http.serve_forever, daemon=True)
        thread.start()
        try:
            yield http
        finally:
            http.stopping.set()
            http.shutdown()
            thread.join()


def run(command, env, cwd):
    result = subprocess.run(command, env=env, cwd=cwd, capture_output=True, text=True, timeout=30)
    assert result.returncode == 0, (command, result.returncode, result.stdout, result.stderr)


ms = Path(sys.argv[1]).resolve()
source = Path(__file__).resolve().with_name("http_client.ms")
standalone = Path(sys.argv[2]).resolve() if len(sys.argv) == 3 else None
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    env = dict(os.environ, http_proxy="http://127.0.0.1:1", https_proxy="http://127.0.0.1:1",
               no_proxy="", NO_PROXY="")
    env.pop("SSL_CERT_FILE", None)
    with server() as plain, server(context := tls(root, plain)) as secure, server(context) as leaving:
        leaving.handle_error = lambda *args: None  # Its clients exit in the middle of requests.
        base = f"http://127.0.0.1:{plain.server_port}"
        trusted = f"https://localhost:{secure.server_port}"
        mismatch = f"https://127.0.0.1:{secure.server_port}"
        trust = dict(env, SSL_CERT_FILE=str(root / "ca.pem"))
        modes = [[]] if standalone else [[], ["--offOptimization"]]
        for flags in modes:
            binary = standalone or root / ("client.exe" if os.name == "nt" else "client")
            if not standalone:
                run([ms, *flags, "--compile", binary, source], env, root)
            for command in [[ms, "run", *flags, source], [binary]]:
                plain.sent.clear()
                run([*command, trusted], env, root)  # Unknown issuer
                plain.stall_start = None
                run([*command, base, trusted, mismatch], trust, root)
                elapsed = time.monotonic() - plain.stall_start
                assert 4.5 <= elapsed < 10, elapsed
                assert sorted(plain.sent) == sorted(BAD_FIELDS), plain.sent
                assert "/oversized" not in plain.paths
                assert "/forbidden" not in plain.paths
                print("passed", "JIT" if command[0] == ms else "native", flags, flush=True)
        assert secure.paths == ["/json"] * (2 * len(modes)), secure.paths

        if not standalone:
            leave = root / ("leave.exe" if os.name == "nt" else "leave")
            leave_source = source.with_name("http_exit.ms")
            url = f"https://localhost:{leaving.server_port}/json"
            run([ms, "--compile", leave, leave_source], env, root)
            # A race: the old cleanup at exit crashed a sizable share of runs.
            for command in [[ms, "run", leave_source], [leave]]:
                run([*command, "wait", url], trust, root)
                for _ in range(40):
                    run([*command, "exit", url], trust, root)
            print("passed exit during requests", flush=True)

            if sys.platform == "linux":
                # libcurl loads on the first request, so other programs work without it.
                linked = subprocess.run(["ldd", leave], capture_output=True, text=True, check=True).stdout
                assert "libm_std" in linked and "libcurl" not in linked, linked
                (root / "libcurl.so.4").write_bytes(b"not a library")
                broken = dict(env, LD_LIBRARY_PATH=str(root))
                result = subprocess.run([ms, "run", source.parent.parent / "examples/06-network/client.ms", base],
                                        env=broken, cwd=root, capture_output=True, text=True, timeout=30)
                assert result.returncode == 1 and "cannot load libcurl.so.4" in result.stderr, result
                print("passed without libcurl", flush=True)
