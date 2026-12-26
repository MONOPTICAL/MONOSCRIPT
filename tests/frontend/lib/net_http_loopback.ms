// expect-output: ok
// Клиент и сервер std вместе: JSON туда, больше 8 МиБ потоком обратно, прежний предел у http.get, 404,
// медленный клиент, обрыв, IPv4 и IPv6. Неверный сертификат проверяет tests/http_client.py
use
|> mono.tests
|> mono.json
|> mono.net.http
|> mono.net.httpserver
|> mono.net.socket
|> mono.net.tcp
|> mono.core.time

// {"parts": n} -> n частей по 64 КиБ, в каждой её номер
[result<void>]parts(httpserver.Request: q, httpserver.Response: r)
|   json.Value root = json.parse(q.text()?)?
|   json.Value count = root.get("parts")?
|   i32 n = count.asInt()?->i32
|   for i in range(n)
|   |   array<u8> part = make<u8>(65536)
|   |   for j in range(len(part))
|   |   |   part[j] = (i % 256)->u8
|   |   r.write(part)?
|   return ok()

[result<void>]big(httpserver.Request: q, httpserver.Response: r)
|   return r.send(make<u8>(8388609))

[result<void>]answer(httpserver.Request: q, httpserver.Response: r)
|   if q.route("POST", "/parts"): return parts(q, r)
|   if q.route("GET", "/big"): return big(q, r)
|   return r.notFound()

[result<void>]exercise(string: host, i32: port)
|   string base = "http://" + sockets.join(host, port)
|   http.Request request = http.Request()
|   request.method = "POST"
|   request.url = base + "/parts"
|   request.json("{\"parts\": 160}")
|   request.maxBody = 10485760
|   http.Stream stream = http.open(request)?
|   assert_eq(stream.status, 200)
|   assert_eq(stream.header("Transfer-Encoding")?, "chunked")
|   array<u8> buffer = make<u8>(50000)
|   i32 total = 0
|   while true
|   |   i32 n = stream.read(buffer)?
|   |   if n == 0: break
|   |   for i in range(n)
|   |   |   if buffer[i]->i32 != ((total + i) / 65536) % 256: return err("wrong byte " + (total + i))
|   |   total += n
|   stream.close()
|   assert_eq(total, 10485760)
|   // Ровно на байт больше прежнего предела
|   result<http.Response> old = http.get(base + "/big")
|   assert_eq(old.ok, false)
|   assert_eq(old.code, http.Error.Limit->i32)
|   http.Request raised = http.Request()
|   raised.url = base + "/big"
|   raised.maxBody = 8388609
|   http.Response whole = http.send(raised)?
|   assert_eq(len(whole.body), 8388609)
|   http.Response missing = http.get(base + "/missing")?
|   assert_eq(missing.status, 404)
|
|   // Половина запроса и тишина: ответ 408
|   TcpStream lazy = tcp.connect(host, port, 2000)?
|   lazy.setTimeout(5000)?
|   lazy.write("GET /big HT")?
|   string answer = lazy.readLine()?
|   assert_eq(answer, "HTTP/1.1 408 Request Timeout")
|   lazy.close()?
|   // Обрыв посреди ответа не мешает следующему клиенту
|   TcpStream leaving = tcp.connect(host, port, 2000)?
|   leaving.write("GET /big HTTP/1.1\r\nHost: a\r\n\r\n")?
|   leaving.readLine()?
|   leaving.close()?
|   http.Response after = http.get(base + "/missing")?
|   assert_eq(after.status, 404)
|   return ok()

[result<void>]run(string: host)
|   httpserver.Server server = httpserver.Server()
|   server.workers = 3
|   server.headerTimeout = 300
|   i32 port = server.listen(host, 0)?
|   serving ^= spawn([result<void>]() -> server.serve(answer))
|   exercise(host, port)?
|   server.shutdown(5000)?
|   result<void> served = wait(serving)?
|   served?
|   // Windows сама повторяет отказ около двух секунд
|   assert(sockets.reason(tcp.connect(host, port, 8000).code) == sockets.Error.Refused)
|   assert_eq(server.serve(answer).ok, false)
|   return ok()

[i32]main()
|   run("127.0.0.1")? else: echo(error.error); return 1
|   // Без IPv6 в системе проверять нечего
|   result<TcpListener> probe = tcp.listen("::1", 0)
|   if probe.ok
|   |   TcpListener listener = probe.value
|   |   _ ^= listener.close()
|   |   run("::1")? else: echo(error.error); return 1
|   echo("ok")
|   return 0
