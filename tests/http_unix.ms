// HTTP over a Unix socket. http_unix.py starts the servers and passes the directory of the socket and the TCP address
use
|> mono.net.http
|> mono.core.os
|> mono.core.time
|> mono.tests

[http.Request]to(string: method, string: socket, string: url)
|   http.Request r = http.Request()
|   r.method = method
|   r.unixSocket = socket
|   r.url = url
|   return r

[void]fails(result<http.Response>: reply, http.Error: expected, string: what)
|   if reply.ok: panic(what + ": succeeded")
|   if reply.code != expected->i32: panic(what + ": code " + reply.code + " " + reply.error)

[result<void>]exchanges(string: socket, string: host)
|   string base = "http://" + host
|   http.Response ping = http.send(to("GET", socket, base + "/_ping"))?
|   assert_eq(ping.status, 200)
|   assert_eq(ping.text()?, "OK")
|   http.Response got = http.send(to("GET", socket, base + "/echo?all=1"))?
|   assert_eq(got.text()?, "GET /echo?all=1 " + host + " ")
|   http.Response named = http.send(to("GET", socket, "http://docker.invalid/echo"))?
|   assert_eq(named.text()?, "GET /echo docker.invalid ")
|   http.Request post = to("POST", socket, base + "/echo")
|   post.json("{\"a\":1}")
|   http.Response posted = http.send(post)?
|   assert_eq(posted.text()?, "POST /echo " + host + " {\"a\":1}")
|   http.Stream stream = http.open(to("GET", socket, base + "/echo"))?
|   assert_eq(ms_bytes_to_string(stream.readAll()?)?, "GET /echo " + host + " ")
|   stream.close()
|   http.Upload upload = http.upload(to("POST", socket, base + "/echo"), -1->i64)?
|   upload.write("one ")?
|   upload.write("two")?
|   http.Stream reply = upload.finish()?
|   assert_eq(ms_bytes_to_string(reply.readAll()?)?, "POST /echo " + host + " one two")
|   reply.close()
|   http.Request big = to("GET", socket, base + "/big")
|   big.maxBody = 99999
|   fails(http.send(big), http.Error.Limit, "body limit")
|   return ok()

// The host of the URL answers over TCP, so a fallback would succeed here
[void]unreachable(string: dir, string: base)
|   fails(http.send(to("GET", dir + "/missing.sock", base + "/_ping")), http.Error.Failed, "missing socket")
|   fails(http.send(to("GET", dir + "/file", base + "/_ping")), http.Error.Failed, "not a socket")
|   string longer = dir + "/"
|   for i in range(200)
|   |   longer = longer + "x"
|   fails(http.send(to("GET", longer, base + "/_ping")), http.Error.Failed, "long path")

[result<void>]redirects(string: socket, string: base)
|   http.Request r = to("GET", socket, base + "/redirect")
|   http.Response plain = http.send(r)?
|   assert_eq(plain.status, 302)
|   r.maxRedirects = 5
|   fails(http.send(r), http.Error.Redirect, "redirect")
|   return ok()

[result<void>]waits(string: socket, string: base)
|   http.Request stall = to("GET", socket, base + "/stall")
|   stall.timeout = 200
|   time.Instant before = time.monotonic()
|   fails(http.send(stall), http.Error.TimedOut, "total")
|   stall.timeout = 0
|   stall.idleTimeout = 200
|   fails(http.send(stall), http.Error.TimedOut, "idle")
|   http.Request canceled = to("GET", socket, base + "/stall")
|   canceled.timeout = 0
|   later ^= spawn([void]():
|   |   time.sleepMillis(200)
|   |   canceled.stop.cancel()
|   )
|   fails(http.send(canceled), http.Error.Canceled, "cancel")
|   wait(later)?
|   http.Request half = to("GET", socket, base + "/half")
|   half.timeout = 0
|   http.Stream open = http.open(half)?
|   closer ^= spawn([void]():
|   |   time.sleepMillis(200)
|   |   open.close()
|   )
|   assert_eq(open.readAll().code, http.Error.Canceled->i32)
|   wait(closer)?
|   assert(before.elapsed().millis() < 5000)
|   return ok()

[result<void>]run(string: dir, string: host)
|   string socket = dir + "/http.sock"
|   string base = "http://" + host
|   exchanges(socket, host)?
|   unreachable(dir, base)
|   redirects(socket, base)?
|   return waits(socket, base)

[i32]main()
|   array<string> args = os.args()
|   if len(args) != 2: return 2
|   run(args[0], args[1])? else: eecho(cstr(error.code) + " " + error.error); return 1
|   echo("ok")
|   return 0
