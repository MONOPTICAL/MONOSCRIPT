# 06. Serve HTTP over TCP

Run a client and a server in the same process using the IPv4 loopback interface.

## Run

Allow local TCP connections. The example needs no external server.

```bash
ms run main.ms
```

## Output

```text
/ -> HTTP/1.0 200 OK | main page
/about -> HTTP/1.0 200 OK | written in MONOSCRIPT
/secret -> HTTP/1.0 404 Not Found | no such page
```

## How it works

1. `tcp.listen("127.0.0.1", 0)` lets the OS choose a port. `localPort()` returns the assigned number.
2. A task accepts three connections in sequence. The pure function `answerTo` builds a response from each request.
3. The client reads until the server closes its end. Each connection has a `finally` block for cleanup.
4. `wait(server)??` unwraps two results. The first reports task failure and the second carries the result of `serve`.

The server assumes each request arrives in one read. A complete HTTP implementation needs to accumulate data across reads until the headers and any body are complete.

## Try it

Add a `/secret` branch to `page` that returns a nonempty body. The third request should now succeed.

## HTTP client

[`client.ms`](client.ms) takes one HTTP or HTTPS URL and prints the status, its category and the decoded text. To try it locally, start a server in this directory.

```bash
python3 -m http.server 8000 --bind 127.0.0.1
```

In another terminal in the same directory, run the client twice to compare a successful response with a missing file.

```bash
ms run client.ms http://127.0.0.1:8000/README.md
ms run client.ms http://127.0.0.1:8000/missing
ms --verify-strict --verbose client.ms
```

Both responses have a status and a body. A connection failure or invalid text returns an error. Stop the server with Ctrl+C.

[All examples](../README.md) · [Source](main.ms) · [Networking](../../LANGUAGE.md#networking) · [HTTP API](../../LANGUAGE.md#http-client) · [Tasks](../../LANGUAGE.md#tasks)
