// Маленький HTTP-сервер и клиент к нему в одной программе
use
|> mono.net.tcp
|> mono.core.strings

[string]page(string: name) @pure
|   if name == "/": return "main page"
|   if name == "/about": return "written in MONOSCRIPT"
|   return ""

[string]answerTo(string: request) @pure
|   // Первая строка запроса: GET /about HTTP/1.0
|   array<string> parts = strings.split(request, " ")
|   string body = ""
|   if len(parts) >= 2: body = page(parts[1])
|   if body == "": return "HTTP/1.0 404 Not Found\r\n\r\nno such page"
|   return "HTTP/1.0 200 OK\r\n\r\n" + body

[result<void>]serve(TcpListener: listener, i32: clients)
|   for i in range(clients)
|   |   TcpStream stream = listener.accept()?
|   |   attempt
|   |   |   // Для примера хватит одного чтения. Настоящий сервер читает до пустой строки
|   |   |   string request = stream.readText()?
|   |   |   stream.write(answerTo(request))?
|   |   finally
|   |   |   _ ^= stream.close()     // закрываем всегда, даже если чтение сорвалось
|   return ok()

[result<string>]get(i32: port, string: name)
|   TcpStream stream = tcp.connect("127.0.0.1", port)?
|   string all = ""
|   attempt
|   |   stream.write("GET " + name + " HTTP/1.0\r\n\r\n")?
|   |   while true
|   |   |   string part = stream.readText()?
|   |   |   if part == "": break     // сервер закрыл соединение, ответ получен целиком
|   |   |   all += part
|   finally
|   |   _ ^= stream.close()
|   return ok(all)

[result<void>]run()
|   TcpListener listener = tcp.listen("127.0.0.1", 0)?   // порт 0: система выберет свободный
|   i32 port = listener.localPort()?
|   server ^= spawn([result<void>]() -> serve(listener, 3))

|   array<string> pages = ["/", "/about", "/secret"]
|   for name in pages
|   |   string answer = get(port, name)?
|   |   array<string> parts = strings.split(answer, "\r\n\r\n")
|   |   if len(parts) < 2: return err("invalid response")
|   |   echo(name + " -> " + parts[0] + " | " + parts[1])

|   wait(server)??                 // первый ? про саму задачу, второй про ответ serve
|   listener.close()?
|   return ok()

[i32]main()
|   run()? else: echo("network error: " + error.error); return 1
|   return 0
