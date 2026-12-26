use
|> mono.net.http
|> mono.core.os
|> mono.json

[result<void>]expectError(result<http.Response>: reply, i32: code)
|   if reply.ok: return err("expected HTTP failure " + code)
|   if reply.code != code: return err("expected error " + code + ", got " + reply.code)
|   return ok()

[result<void>]checkFields(string: base)
|   http.Response valid = http.get(base + "/fields")?
|   if valid.status != 200 or valid.text()? != "ok": return err("wrong control response")
|   string seen = ""
|   for field in valid.headers
|   |   if field == "X-Test: valid" or field == "X-Empty:" or field == "X-Tab: a\tb" or field == "X-End: done"
|   |   |   seen += field
|   if seen != "X-Test: validX-Empty:X-Tab: a\tbX-End: done": return err("lost response fields or trailer")
|   array<string> paths = ["/bad-name", "/bad-control", "/bad-del", "/bad-status", "/bad-nul"]
|   i32 i = 0
|   while i >= 0 and i < len(paths)
|   |   result<http.Response> bad = http.get(base + paths[i])
|   |   expectError(bad, 3)?
|   |   if bad.error != "http: malformed response header" and bad.error != "http: malformed response"
|   |   |   return err("wrong malformed field diagnostic")
|   |   i += 1
|   return ok()

[result<void>]checkLimits(string: base)
|   string pad = "x"
|   for i in range(15)
|   |   pad += pad
|   if len(pad) != 32768: return err("wrong header padding")
|   // Two 32 KiB fields, including the name, separator and CRLF.
|   string line = "X-Pad: " + substr(pad, 0, 32759)
|   http.Response sent = http.request("GET", base + "/request-limit", [line, line], [])?
|   if sent.status != 200: return err("wrong request headers")
|   expectError(http.request("GET", base + "/oversized", [line, line + "x"], []), 3)?
|   http.Response received = http.get(base + "/response-limit")?
|   if received.status != 200 or received.text()? != "ok": return err("wrong final response")
|   if len(received.headers) != 1: return err("interim headers leaked")
|   expectError(http.get(base + "/response-over"), 3)?
|   array<u8> payload = make<u8>(8388608)
|   payload[8388607] = 42
|   http.Response echoBody = http.request("POST", base + "/body-limit", [], payload)?
|   array<u8> returned = echoBody.body
|   if len(returned) != 8388608: return err("wrong boundary body length")
|   if returned[8388607] != 42: return err("wrong last byte")
|   return ok()

[result<void>]exercise(string: base, string: trusted, string: mismatch)
|   http.Response secure = http.get(trusted + "/json")?
|   if secure.status != 200: return err("wrong HTTPS status")
|   json.Value root = json.parse(secure.text()?)?
|   json.Value number = root.get("answer")?
|   if number.asInt()? != 42->i64: return err("wrong JSON value")
|   expectError(http.get(mismatch), 5)?
|   checkFields(base)?
|   checkLimits(base)?
|
|   array<string> headers = ["X-Test: one", "X-Test: two", "Content-Type: application/octet-stream"]
|   array<u8> bytes = [65, 0, 255, 66]
|   http.Response reply = http.request("POST", base + "/echo", headers, bytes)?
|   if reply.status != 201: return err("wrong POST status")
|   string fields = ""
|   for field in reply.headers
|   |   if field == "X-Reply: one" or field == "X-Reply: two": fields += field
|   if fields != "X-Reply: oneX-Reply: two": return err("wrong repeated fields")
|   array<u8> data = reply.body
|   if len(data) != 4: return err("wrong body length")
|   if data[0]->i32 != 65: return err("wrong byte 0")
|   if data[1]->i32 != 0: return err("wrong NUL byte")
|   if data[2]->i32 != 255: return err("wrong byte 2")
|   if data[3]->i32 != 66: return err("wrong byte 3")
|   result<string> decoded = reply.text()
|   if decoded.ok: return err("accepted NUL in text")
|
|   array<i32> statuses = [302, 404, 500]
|   i32 i = 0
|   while i >= 0 and i < len(statuses)
|   |   status ^= statuses[i]
|   |   i += 1
|   |   http.Response page = http.get(base + "/" + status)?
|   |   if page.status != status: return err("wrong response status")
|   |   if page.text()? != "page": return err("wrong response text")
|   array<string> urls = ["file:///unused", "ftp://localhost/", "localhost", "http:///", "http://user:secret@localhost/", base + "\r\nX: bad"]
|   i32 j = 0
|   while j >= 0 and j < len(urls)
|   |   url ^= urls[j]
|   |   j += 1
|   |   result<http.Response> invalid = http.get(url)
|   |   expectError(invalid, 1)?
|   |   if invalid.error != "http: invalid request": return err("wrong invalid URL error")
|   array<string> lines = ["bad", "bad name: a", "Name:", "X: y\r\nZ: z", "X: a\nb", "hOSt: localhost", "Content-Length: 1", "Transfer-Encoding: chunked"]
|   i32 k = 0
|   while k >= 0 and k < len(lines)
|   |   line ^= lines[k]
|   |   k += 1
|   |   expectError(http.request("GET", base, [line], []), 1)?
|   array<string> methods = ["", "get", "CONNECT", "GE T", "GET\r\nX: y", "TRACE1"]
|   i32 m = 0
|   while m >= 0 and m < len(methods)
|   |   expectError(http.request(methods[m], base, [], []), 1)?
|   |   m += 1
|   expectError(http.request("GET", base, [], bytes), 1)?
|   array<u8> oversized = make<u8>(8388609)
|   expectError(http.request("POST", base + "/oversized", [], oversized), 3)?
|   expectError(http.get(base + "/drop"), 2)?
|   expectError(http.get(base + "/headers"), 3)?
|   expectError(http.get(base + "/large"), 3)?
|   expectError(http.get(base + "/stall"), 4)?
|   return ok()

[i32]main()
|   array<string> args = os.args()
|   if len(args) == 1
|   |   expectError(http.get(args[0]), 5)? else: eecho(error.error); return 1
|   |   return 0
|   if len(args) != 3: return 2
|   exercise(args[0], args[1], args[2])? else: eecho(error.error); return 1
|   return 0
