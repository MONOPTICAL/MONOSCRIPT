// The server for http_server.py. Arguments: address to listen on, milliseconds that shutdown waits.
// Prints the port to stderr, which is not buffered, stops after a request to /stop
use
|> mono.net.httpserver
|> mono.net.url
|> mono.core.os
|> mono.core.time
|> mono.core.parse

[result<void>]echoBody(httpserver.Request: q, httpserver.Response: r)
|   string body = q.text()?
|   r.header("X-Method", q.method)
|   return r.send(body)

[result<void>]describe(httpserver.Request: q, httpserver.Response: r)
|   url.Query query = q.query()?
|   array<string> tags = query.all("tag")
|   array<string> seen = q.all("x-seen")
|   string text = q.param("id") + " " + len(tags) + " " + len(seen)
|   for tag in tags
|   |   text += " " + tag
|   return r.json(text)

[result<void>]pattern(httpserver.Request: q, httpserver.Response: r)
|   array<u8> part = make<u8>(251 * 256)
|   for i in range(len(part))
|   |   part[i] = (i % 251)->u8
|   for i in range(300)
|   |   r.write(part)?
|   return ok()

// The answer grows while the request is still arriving
[result<void>]both(httpserver.Request: q, httpserver.Response: r)
|   array<u8> buffer = make<u8>(1000)
|   while true
|   |   i32 n = q.read(buffer)?
|   |   if n == 0: return ok()
|   |   array<u8> part = make<u8>(n)
|   |   copyInto(part, 0, buffer, 0, n)
|   |   r.write(part)?
|   return ok()

[result<void>]status(httpserver.Request: q, httpserver.Response: r)
|   r.status = parse.int32(q.param("code"))?
|   return r.send("body")

[result<void>]slow(httpserver.Request: q, httpserver.Response: r)
|   time.sleepMillis(700)
|   return r.send("slow")

[result<void>]broken(httpserver.Request: q, httpserver.Response: r)
|   string how = q.param("how")
|   if how == "error": return err("secret reason")
|   if how == "header": r.header("X-A", "a\r\nX-B: b")
|   if how == "length": r.header("Content-Length", "1")
|   if how == "status": r.status = 99
|   if how == "stream" or how == "late": r.write("part")?
|   if how == "panic" or how == "late"
|   |   array<i32> empty = []
|   |   echo(cstr(empty[len(how)]))
|   if how == "stream": return err("too late")
|   return r.send("sent")

[result<void>]answer(httpserver.Request: q, httpserver.Response: r, chan<i32>: stop)
|   if q.route("GET", "/"): return r.send("root")
|   if q.route("POST", "/echo") or q.route("PUT", "/echo"): return echoBody(q, r)
|   if q.route("GET", "/items/new"): return r.send("new item")
|   if q.route("GET", "/items/{id}"): return describe(q, r)
|   if q.route("GET", "/files/{path...}"): return r.send(q.param("path"))
|   if q.route("GET", "/pattern"): return pattern(q, r)
|   if q.route("POST", "/both"): return both(q, r)
|   if q.route("GET", "/status/{code}"): return status(q, r)
|   if q.route("GET", "/slow"): return slow(q, r)
|   if q.route("GET", "/broken/{how}"): return broken(q, r)
|   if q.route("POST", "/ignore"): return r.send("ignored")
|   if q.route("GET", "/stop")
|   |   send(stop, 1)
|   |   return r.send("stopping")
|   return r.notFound()

[result<void>]run()
|   array<string> args = os.args()
|   httpserver.Server server = httpserver.Server()
|   server.workers = 4
|   server.maxHeaders = 2000
|   server.maxBody = 100000
|   server.headerTimeout = 600
|   server.bodyTimeout = 600
|   server.writeTimeout = 1500
|   server.idleTimeout = 600
|   chan<i32> stop = chan(10)
|   i32 port = server.listen(args[0], 0)?
|   eecho(cstr(port))
|   served ^= spawn([result<void>]():
|   |   return server.serve([result<void>](httpserver.Request: q, httpserver.Response: r) -> answer(q, r, stop))
|   )
|   _ ^= recv(stop)
|   result<void> stopped = server.shutdown(parse.int32(args[1])?)
|   string outcome = "clean"
|   if !stopped.ok: outcome = stopped.error
|   result<void> ended = wait(served)?
|   ended?
|   echo(outcome)
|   return ok()

[i32]main()
|   run()? else: eecho(error.error); return 1
|   return 0
