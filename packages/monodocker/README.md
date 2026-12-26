# monodocker

A read-only client of [Docker Engine](https://docs.docker.com/reference/api/engine/) for MONOSCRIPT. It talks to the Unix socket of the daemon and does not run the Docker CLI. Linux only for now.

```toml
[dependencies]
monodocker = { path = "../monodocker", effects = ["net.connect", "net.read", "net.write"] }
```

```ms
use monodocker

[result<void>]show()
|   monodocker.Client docker = monodocker.Client("/var/run/docker.sock")
|   array<monodocker.Container> containers = docker.containers(true)?
|   for c in containers
|   |   echo(c.name() + " " + c.image + " " + c.state)
|   return ok()
```

| Call | Result |
| --- | --- |
| `ping()` | `result<void>`, whether the daemon answers |
| `version()` | `result<Version>`: `engine`, `api` and `minApi` of the daemon |
| `apiVersion()` | `result<string>`: the newest API version both sides speak. The package knows 1.25 to 1.57. The client asks once and keeps the answer |
| `containers(all)` | `result<array<Container>>`: `id`, `names`, `image`, `state`. With `false` only running ones |

`names` are as Docker gives them, with a slash in front. `name()` is the first one without the slash, or an empty string. `client.timeout` is the limit for one request in milliseconds, 5000 by default.

## The socket from the environment

`fromEnv(path)` takes the first of these: the given path if it is not empty, `DOCKER_HOST` if it is not empty, `/var/run/docker.sock`. It lives in its own module and needs one more effect, `env.read`. `Client(path)` does not.

```toml
monodocker = { path = "../monodocker", effects = ["env.read", "net.connect", "net.read", "net.write"] }
```

```ms
use monodocker, monodocker.env

[result<void>]check()
|   monodocker.Client docker = monodocker.fromEnv("")?
|   return docker.ping()
```

`DOCKER_HOST` must be `unix://` with an absolute path, such as `unix:///run/user/1000/docker.sock` of rootless Docker. Any other value is an error, so that the client never talks to a different daemon by accident. Docker contexts are not read.

## Errors

| Code | Meaning |
| --- | --- |
| 1 to 7 | No answer: the codes of `http.Error`. 2 is a missing socket or no permission for it, 4 is a timeout |
| 100 to 599 | The HTTP status of the daemon. The text is its `message`, or `docker: HTTP 500` without one |
| 1001 | The answer is not valid JSON or lacks a field |
| 1002 | No common API version |
| 1003 | `DOCKER_HOST` cannot be read or is not `unix://` with an absolute path |

## Check with a real daemon

From the root of the repository:

```bash
python3 -I tests/monodocker.py ./ms /var/run/docker.sock
```

Pass `env` instead of the path to use `DOCKER_HOST`.

It prints the ID, name, image and state of every container and changes nothing. Access to the socket of a daemon that runs as root amounts to root rights on the host.
