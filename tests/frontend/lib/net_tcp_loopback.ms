// expect-output: ok
// TCP через loopback: адрес собеседника, UTF-8 на границе чтений, EOF, таймаут, повторный bind
use
|> mono.tests
|> mono.net.tcp
|> mono.net.socket

[result<void>]run()
|   TcpListener server = tcp.listen("", 0)?
|   i32 port = server.localPort()?
|   TcpStream client = tcp.connect("localhost", port)?
|   TcpStream peer = server.accept()?
|   assert_eq(sockets.host(peer.peer()), "127.0.0.1")
|   assert_eq(sockets.format(client.peer()), "127.0.0.1:" + cstr(port))
|
|   // "п" и первый байт "р": readText отдаёт только целую букву, хвост ждёт следующего чтения
|   array<u8> text = ms_bytes_from_string("привет")
|   client.write(ms_bytes_slice(text, 0, 3))?
|   assert_eq(peer.readText()?, "п")
|   client.write(ms_bytes_slice(text, 3, len(text)))?
|   assert_eq(peer.readText()?, "ривет")
|
|   // Пустой ответ до таймаута это ошибка "timed out", а не зависание
|   peer.setTimeout(50)?
|   result<string> nothing = peer.readText()
|   assert_eq(nothing.ok, false)
|   assert_eq(nothing.error, "timed out")
|
|   client.shutdownWrite()?
|   assert_eq(peer.readText()?, "")
|
|   // Сервер закрывает первым: его порт уходит в TIME_WAIT, но SO_REUSEADDR даёт занять его снова
|   peer.close()?
|   client.close()?
|   server.close()?
|   TcpListener again = tcp.listen("127.0.0.1", port)?
|   again.close()?
|
|   assert_eq(tcp.connect("localhost", 70000).ok, false)
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   echo("ok")
|   return 0
