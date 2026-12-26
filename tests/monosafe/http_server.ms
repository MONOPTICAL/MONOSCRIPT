// Весь API mono.net.httpserver и всё, что он берёт из std, проходит strict. Поведение проверяет tests/http_server.py
use mono.net.httpserver, mono.net.url, mono.core.time

[result<void>]upload(httpserver.Request: q, httpserver.Response: r)
|   array<u8> buffer = make<u8>(4096)
|   i64 total = 0
|   while true
|   |   i32 n = q.read(buffer)?
|   |   if n == 0: break
|   |   total += n->i64
|   r.status = 201
|   r.header("X-Total", "" + total)
|   return r.json("{}")

[result<void>]answer(httpserver.Request: q, httpserver.Response: r)
|   if q.route("GET", "/"): return r.send("root")
|   if q.route("POST", "/upload"): return upload(q, r)
|   if q.route("POST", "/echo"): return r.send(q.readAll()?)
|   if q.route("GET", "/files/{path...}"): return r.send(q.param("path") + q.path + q.remote.port)
|   if q.route("PUT", "/items/{id}")
|   |   url.Query query = q.query()?
|   |   array<string> tags = q.all("X-Tag")
|   |   r.write(query.get("key")?)?
|   |   r.write(q.header("Accept")? + len(tags))?
|   |   return r.write(q.text()?)
|   return r.notFound()

[result<void>]run()
|   httpserver.Server server = httpserver.Server()
|   server.workers = 4
|   server.listen("127.0.0.1", 0)?
|   stopping ^= spawn([result<void>]():
|   |   time.sleepMillis(100)
|   |   return server.shutdown(1000)
|   )
|   server.serve(answer)?
|   return wait(stopping)?

[i32]main()
|   run()? else: eecho(error.error); return 1
|   return 0
