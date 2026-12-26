"""packages/monodocker as a dependency, against a fake Docker Engine on a Unix socket.

With a second argument, the path of a real socket or "env" for DOCKER_HOST, it only lists the containers of that daemon.
"""
from http.server import BaseHTTPRequestHandler
import json
import os
from pathlib import Path
import socketserver
import subprocess
import sys
import tempfile
import threading

ms = Path(sys.argv[1]).resolve()
package = Path(__file__).resolve().parent.parent / "packages/monodocker"
if len(sys.argv) > 2:
    socket = [] if sys.argv[2] == "env" else [Path(sys.argv[2]).absolute()]
    sys.exit(subprocess.run([ms, "run", "examples/containers.ms", *socket], cwd=package, timeout=60).returncode)

RUNNING = {"Id": "aaa", "Names": ["/web", "/other/alias"], "Image": "nginx", "State": "running", "Extra": {"x": [1]}}
STOPPED = {"Id": "bbb", "Names": [], "Image": "sha256:1", "State": "exited"}


def version(low, high):
    return 200, {"Version": "9.9", "ApiVersion": high, "MinAPIVersion": low, "Components": []}


LIST = "/v1.43/containers/json?all="
GOOD = {"/_ping": (200, b"OK"), "/version": version("1.24", "1.43"), LIST + "0": (200, [RUNNING]),
        LIST + "1": (200, [RUNNING, STOPPED])}
# name: what differs from GOOD
DAEMONS = {
    "good": {},
    "empty": {LIST + "0": (200, []), LIST + "1": (200, [])},
    "newer": {"/version": version("1.99", "1.120")},
    "older": {"/version": version("1.2", "1.9")},
    "forbidden": {path: (403, {"message": "access denied"}) for path in GOOD},
    "plain": {LIST + "0": (500, b"<html>"), LIST + "1": (404, {"other": 1})},
    "broken": {"/_ping": (200, b"NO"), "/version": version("1.24", "1.43"), LIST + "0": (200, b'[{"Id": "a'),
               LIST + "1": (200, [{"Id": "a"}])},
}
# ping, version, containers(false), containers(true)
LOW, HIGH = "web:nginx:running", "web:nginx:running :sha256:1:exited"
EXPECTED = {
    "good": ["ok", "9.9 1.24 1.43", LOW, HIGH],
    "empty": ["ok", "9.9 1.24 1.43", "", ""],
    "newer": ["ok", "9.9 1.99 1.120"] + ["1002 docker: no common API version: the client speaks 1.25 to 1.57, the daemon 1.99 to 1.120"] * 2,
    "older": ["ok", "9.9 1.2 1.9"] + ["1002 docker: no common API version: the client speaks 1.25 to 1.57, the daemon 1.2 to 1.9"] * 2,
    "forbidden": ["403 access denied"] * 4,
    "plain": ["ok", "9.9 1.24 1.43", "500 docker: HTTP 500", "404 docker: HTTP 404"],
    "broken": ["1001 docker: unexpected answer to ping", "9.9 1.24 1.43", "1001 docker: json: ", "1001 docker: no field Image"],
    "missing": ["2 http: transfer failed"] * 4,
}
APP = """use
|> mono.core.os
|> monodocker

[string]listed(result<array<monodocker.Container>>: found)
|   if !found.ok: return "" + found.code + " " + found.error
|   string line = ""
|   for c in found.value
|   |   if line != "": line = line + " "
|   |   line = line + c.name() + ":" + c.image + ":" + c.state
|   return line

[i32]main()
|   for socket in os.args()
|   |   monodocker.Client docker = monodocker.Client(socket)
|   |   result<void> ping = docker.ping()
|   |   if ping.ok: echo("ok")
|   |   else: echo("" + ping.code + " " + ping.error)
|   |   result<monodocker.Version> v = docker.version()
|   |   if v.ok: echo(v.value.engine + " " + v.value.minApi.text() + " " + v.value.api.text())
|   |   else: echo("" + v.code + " " + v.error)
|   |   echo(listed(docker.containers(false)))
|   |   echo(listed(docker.containers(true)))
|   return 0
"""
# Two clients: from the environment alone and with the path from the first argument
ENV_APP = """use
|> mono.core.os
|> monodocker
|> monodocker.env

[void]show(string: path)
|   result<monodocker.Client> docker = monodocker.fromEnv(path)
|   if !docker.ok: echo("" + docker.code + " " + docker.error)
|   else: echo(docker.value.socket + " " + docker.value.ping().ok)

[i32]main()
|   array<string> args = os.args()
|   show("")
|   show(args[0])
|   return 0
"""
NETWORK = ["net.connect", "net.read", "net.write"]


def manifest(effects):
    return ('[package]\nname = "app"\nversion = "0.1.0"\n[dependencies]\n'
            f'monodocker = {{ path = {json.dumps(str(package))}, effects = {json.dumps(effects)} }}\n')


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        self.server.seen.append(self.path)
        status, body = self.server.answers.get(self.path, (400, {"message": "unexpected " + self.path}))
        body = body if isinstance(body, bytes) else json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


class Daemon(socketserver.ThreadingMixIn, socketserver.UnixStreamServer):
    daemon_threads = True


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    daemons = {}
    for name, changes in DAEMONS.items():
        daemons[name] = daemon = Daemon(str(root / name), Handler)
        daemon.answers, daemon.seen = {**GOOD, **changes}, []
        threading.Thread(target=daemon.serve_forever, daemon=True).start()
    (root / "src").mkdir()
    (root / "src/main.ms").write_text(APP)
    (root / "monoscript.toml").write_text(manifest(NETWORK))  # an explicit path needs no env.read
    subprocess.run([ms, "build"], cwd=root, check=True, timeout=60, stdout=subprocess.DEVNULL)
    for kind, command in {"JIT": [ms, "run", "--"], "native": [root / "build/app"]}.items():
        result = subprocess.run([*command, *(root / name for name in EXPECTED)], cwd=root, capture_output=True, text=True, timeout=60)
        lines = result.stdout.split("\n")
        assert result.returncode == 0, (kind, result)
        for number, (name, expected) in enumerate(EXPECTED.items()):
            got = lines[number * 4:number * 4 + 4]
            for want, line in zip(expected, got, strict=True):
                # The text of the JSON parser is its own business
                assert line == want or (want.endswith("json: ") and line.startswith(want)), (kind, name, want, line)
        # The version is agreed once: version() itself asks, then the first containers()
        seen = daemons["good"].seen
        assert seen == ["/_ping", "/version", "/version", LIST + "0", LIST + "1"], (kind, seen)
        seen.clear()
        print("passed", kind, flush=True)

    (root / "src/main.ms").write_text(ENV_APP)
    refused = subprocess.run([ms, "check"], cwd=root, capture_output=True, text=True, timeout=60)
    assert refused.returncode == 1 and "E0423" in refused.stderr and "env.read" in refused.stderr, refused
    (root / "monoscript.toml").write_text(manifest([*NETWORK, "env.read"]))
    subprocess.run([ms, "build"], cwd=root, check=True, timeout=60, stdout=subprocess.DEVNULL)
    # Whether anybody answers at the default socket depends on the machine
    default, wrong = "/var/run/docker.sock ", "1003 docker: DOCKER_HOST must be unix:// with an absolute path"
    for host, first in {None: default, "": default, f"unix://{root}/empty": f"{root}/empty true",
                        "tcp://127.0.0.1:2375": wrong, "unix://relative": wrong}.items():
        env = {key: value for key, value in os.environ.items() if key != "DOCKER_HOST"}
        if host is not None:
            env["DOCKER_HOST"] = host
        for kind, command in {"JIT": [ms, "run", "--"], "native": [root / "build/app"]}.items():
            result = subprocess.run([*command, root / "good"], cwd=root, env=env, capture_output=True, text=True, timeout=60)
            lines = result.stdout.split("\n")
            assert lines[0].startswith(first) and lines[1] == f"{root}/good true", (kind, host, result)
    print("passed environment", flush=True)
    listing = subprocess.run([ms, "run", "examples/containers.ms", root / "good"], cwd=package,
                             capture_output=True, text=True, timeout=60)
    assert "Docker Engine 9.9, API 1.43\naaa web nginx running\nbbb  sha256:1 exited\n" in listing.stdout, listing
    subprocess.run([ms, "test"], cwd=package, check=True, timeout=60, stdout=subprocess.DEVNULL)
    print("passed package")
