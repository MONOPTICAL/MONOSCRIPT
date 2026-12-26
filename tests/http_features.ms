// Client features beyond http.get. http_features.py starts the servers and passes their addresses
use
|> mono.net.http
|> mono.net.socket
|> mono.core.os
|> mono.core.time
|> mono.tests

[http.Request]to(string: method, string: url)
|   http.Request r = http.Request()
|   r.method = method
|   r.url = url
|   return r

[void]fails(result<http.Response>: reply, http.Error: expected, string: what)
|   if reply.ok: panic(what + ": succeeded")
|   if reply.code != expected->i32: panic(what + ": code " + reply.code + " " + reply.error)

// The server answers "METHOD content-type body"
[result<void>]methods(string: base)
|   array<string> names = ["PUT", "PATCH", "DELETE", "POST", "OPTIONS"]
|   for name in names
|   |   http.Request r = to(name, base + "/echo")
|   |   http.Response empty = http.send(r)?
|   |   // Without a body type of its own POST is a form, as before
|   |   string kind = "-"
|   |   if name == "POST": kind = "application/x-www-form-urlencoded"
|   |   assert_eq(empty.text()?, name + " " + kind + " ")
|   |   r.json("{\"a\":1}")
|   |   http.Response reply = http.send(r)?
|   |   assert_eq(reply.text()?, name + " application/json {\"a\":1}")
|   http.Request typeless = to("PUT", base + "/echo")
|   typeless.text("x")
|   http.Response put = http.send(typeless)?
|   assert_eq(put.text()?, "PUT - x")
|   http.Response head = http.request("HEAD", base + "/sized", [], [])?
|   assert_eq(head.header("content-length")?, "9437184")
|   assert_eq(len(head.body), 0)
|   http.Response fields = http.get(base + "/cookies")?
|   array<string> cookies = fields.all("SET-COOKIE")
|   assert_eq(len(cookies), 2)
|   assert_eq(cookies[1], "b=2")
|   assert_eq(fields.header("Set-Cookie")?, "a=1")
|   assert_eq(fields.header("Missing").ok, false)
|   return ok()

[result<void>]limits(string: base)
|   // 9 MiB: over the default limit, under a raised one
|   fails(http.get(base + "/sized"), http.Error.Limit, "default body limit")
|   http.Request big = to("GET", base + "/sized")
|   big.maxBody = 9437184
|   http.Response whole = http.send(big)?
|   assert_eq(len(whole.body), 9437184)
|   big.maxBody = 9437183
|   fails(http.send(big), http.Error.Limit, "raised limit")
|   big.maxBody = -1
|   whole = http.send(big)?
|   assert_eq(len(whole.body), 9437184)
|   http.Request small = to("GET", base + "/cookies")
|   small.maxHeaders = 40
|   fails(http.send(small), http.Error.Limit, "header limit")
|   return ok()

[result<i64>]drain(http.Stream: stream, i32: size)
|   array<u8> buffer = make<u8>(size)
|   i64 total = 0
|   while true
|   |   i32 n = stream.read(buffer)?
|   |   if n == 0: return ok(total)
|   |   for i in range(n)
|   |   |   if buffer[i] != ((total + i->i64) % 251)->u8: return err("wrong byte " + (total + i->i64))
|   |   total += n->i64
|   return err("unreachable")

[result<void>]streams(string: base)
|   http.Request r = to("GET", base + "/pattern")
|   r.maxBody = -1
|   http.Stream stream = http.open(r)?
|   assert_eq(stream.status, 200)
|   assert_eq(stream.header("X-End").ok, false)
|   assert(drain(stream, 10007)? == 20000000->i64)
|   assert_eq(stream.header("X-End")?, "done")
|   stream.close()
|   assert_eq(stream.read(make<u8>(1)).code, http.Error.Canceled->i32)
|   // The limit works for a stream too, after the allowed part
|   r.maxBody = 1000000
|   http.Stream limited = http.open(r)?
|   assert_eq(drain(limited, 4096).code, http.Error.Limit->i32)
|   limited.close()
|   // The broken connection is an error, not the end of the body
|   http.Stream broken = http.open(to("GET", base + "/broken"))?
|   assert_eq(broken.status, 200)
|   assert_eq(broken.readAll().code, http.Error.Failed->i32)
|   broken.close()
|
|   array<i64> sizes = [-1, 3000000]
|   for size in sizes
|   |   http.Upload upload = http.upload(to("POST", base + "/count"), size)?
|   |   array<u8> part = make<u8>(100000)
|   |   for i in range(30)
|   |   |   upload.write(part)?
|   |   http.Stream reply = upload.finish()?
|   |   string expected = "chunked 3000000"
|   |   if size > 0->i64: expected = "3000000 3000000"
|   |   assert_eq(ms_bytes_to_string(reply.readAll()?)?, expected)
|   |   reply.close()
|   http.Upload short = http.upload(to("POST", base + "/count"), 10->i64)?
|   short.write("123")?
|   assert_eq(short.finish().code, http.Error.Invalid->i32)
|   short.close()
|   http.Upload long = http.upload(to("POST", base + "/count"), 2->i64)?
|   assert_eq(long.write("123").code, http.Error.Invalid->i32)
|   long.close()
|   return ok()

[result<void>]redirects(string: base, string: other, string: secure)
|   http.Response plain = http.get(base + "/to/echo")?
|   assert_eq(plain.status, 302)
|   http.Request r = to("GET", base + "/a/b/relative")
|   r.maxRedirects = 5
|   http.Response reply = http.send(r)?
|   assert_eq(reply.status, 200)
|   assert_eq(reply.url, base + "/a/show?x=1#part")
|   // POST turns into GET without a body after 302 and 303, and stays as it is after 307 and 308
|   array<string> codes = ["301", "302", "303", "307", "308"]
|   for code in codes
|   |   http.Request post = to("POST", base + "/code/" + code)
|   |   post.maxRedirects = 1
|   |   post.json("{}")
|   |   string expected = "GET - "
|   |   if code == "307" or code == "308": expected = "POST application/json {}"
|   |   http.Response turned = http.send(post)?
|   |   assert_eq(turned.text()?, expected)
|   http.Request loop = to("GET", base + "/loop")
|   loop.maxRedirects = 3
|   fails(http.send(loop), http.Error.Redirect, "loop")
|   // Secrets stay on their own site
|   http.Request secret = to("GET", base + "/show-other")
|   secret.maxRedirects = 1
|   secret.header("Authorization", "secret")
|   secret.header("Cookie", "secret")
|   secret.header("X-Plain", "kept")
|   http.Response stripped = http.send(secret)?
|   assert_eq(stripped.text()?, "None None kept")
|   secret.url = base + "/a/b/relative"
|   http.Response kept = http.send(secret)?
|   assert_eq(kept.text()?, "secret secret kept")
|   assert_eq(len(secret.headers), 3)
|   http.Request file = to("GET", base + "/to-file")
|   file.maxRedirects = 1
|   fails(http.send(file), http.Error.Redirect, "file")
|   http.Request down = to("GET", secure + "/show-other")
|   down.maxRedirects = 1
|   fails(http.send(down), http.Error.Redirect, "downgrade")
|   down.allowDowngrade = true
|   http.Response lower = http.send(down)?
|   assert_eq(lower.url, other + "/show")
|   return ok()

[result<void>]waits(string: base)
|   // Twelve bytes 100 ms apart: the total time is longer than the idle limit, and no single wait is
|   http.Request drip = to("GET", base + "/drip")
|   drip.idleTimeout = 700
|   http.Response dripped = http.send(drip)?
|   assert_eq(dripped.text()?, "xxxxxxxxxxxx")
|   drip.timeout = 400
|   fails(http.send(drip), http.Error.TimedOut, "total")
|   http.Request stall = to("GET", base + "/stall")
|   stall.idleTimeout = 200
|   time.Instant before = time.monotonic()
|   fails(http.send(stall), http.Error.TimedOut, "idle")
|   assert(before.elapsed().millis() < 2000)
|   http.Request wrong = to("GET", base + "/show")
|   wrong.timeout = -1
|   fails(http.send(wrong), http.Error.Invalid, "negative timeout")
|
|   http.Request canceled = to("GET", base + "/stall")
|   canceled.timeout = 0
|   assert_eq(stall.stop.isCanceled(), false)
|   later ^= spawn([void]():
|   |   time.sleepMillis(200)
|   |   canceled.stop.cancel()
|   )
|   before = time.monotonic()
|   fails(http.send(canceled), http.Error.Canceled, "cancel")
|   assert(before.elapsed().millis() < 2000)
|   wait(later)?
|   assert_eq(stall.stop.isCanceled(), false)
|   // close in another task ends a read
|   http.Request half = to("GET", base + "/half")
|   half.timeout = 0
|   http.Stream open = http.open(half)?
|   closer ^= spawn([void]():
|   |   time.sleepMillis(200)
|   |   open.close()
|   )
|   assert_eq(open.readAll().code, http.Error.Canceled->i32)
|   wait(closer)?
|   return ok()

[result<void>]run(string: base, string: other, string: secure)
|   methods(base)?
|   limits(base)?
|   streams(base)?
|   redirects(base, other, secure)?
|   return waits(base)

[i32]main()
|   array<string> args = os.args()
|   if len(args) != 3: return 2
|   run(args[0], args[1], args[2])? else: eecho(cstr(error.code) + " " + error.error); return 1
|   echo("ok")
|   return 0
