// expect-output: ok
// Причина ошибки, адреса с портом, срок и отмена подключения. DNS со сроком идёт через второй поток
use
|> mono.tests
|> mono.net.tcp
|> mono.net.socket
|> mono.core.time

[void]same(i32: code, sockets.Error: expected, i32: line)
|   if sockets.reason(code) != expected: panic("wrong reason for case " + line + ": code " + code)

[result<void>]addresses()
|   sockets.HostPort six = sockets.split("[::1]:80")?
|   assert_eq(six.host, "::1")
|   assert_eq(six.port, 80)
|   sockets.HostPort named = sockets.split("example.org:65535")?
|   assert_eq(named.host, "example.org")
|   assert_eq(sockets.join("::1", 8080), "[::1]:8080")
|   assert_eq(sockets.join("a", 1), "a:1")
|   assert_eq(sockets.format(sockets.parse("10.0.0.1:7")?), "10.0.0.1:7")
|   assert_eq(sockets.format(sockets.parse("[::ffff:0:1]:7")?), "0.0.0.1:7")
|   array<string> bad = ["a", "a:", ":", "::1:80", "[::1]", "[a]:1", "[::1]x:1", "a:65536", "a:-1", "a: 1", "a:123456", "[a:1", "example.org:80"]
|   for text in bad
|   |   if sockets.parse(text).ok: panic("accepted " + text)
|   return ok()

[result<void>]reasons()
|   TcpListener server = tcp.listen("127.0.0.1", 0)?
|   i32 port = server.localPort()?
|   same(tcp.listen("127.0.0.1", port).code, sockets.Error.InUse, 1)
|   TcpStream client = tcp.connect("127.0.0.1", port)?
|   TcpStream peer = server.accept()?
|   client.setTimeout(30)?
|   same(client.readLine().code, sockets.Error.TimedOut, 2)
|   peer.write("half")?
|   peer.close()?
|   same(client.readLine().code, sockets.Error.Ended, 3)
|   client.close()?
|   same(client.readLine().code, sockets.Error.Closed, 4)
|   server.close()?
|   same(tcp.connect("127.0.0.1", port).code, sockets.Error.Refused, 5)
|   // Windows сама повторяет отказ около двух секунд
|   same(tcp.connect("127.0.0.1", port, 8000).code, sockets.Error.Refused, 6)
|   same(tcp.connect("127.0.0.1", 70000).code, sockets.Error.Invalid, 7)
|   same(tcp.connect("127.0.0.1", port, -1).code, sockets.Error.Invalid, 8)
|   same(tcp.connect("bad host name", port).code, sockets.Error.Unresolved, 9)
|   same(tcp.connect("bad host name", port, 5000).code, sockets.Error.Unresolved, 10)
|   same(0, sockets.Error.Other, 11)
|   return ok()

[result<void>]cancellation()
|   // Очередь слушателя забита: подключение висит, пока его не отменят
|   TcpListener server = tcp.listen("127.0.0.1", 0)?
|   i32 port = server.localPort()?
|   array<TcpStream> waiting = []
|   result<TcpStream> last = tcp.connect("127.0.0.1", port, 200)
|   while last.ok and len(waiting) < 1000
|   |   push(waiting, last.value)
|   |   last = tcp.connect("127.0.0.1", port, 200)
|   NetCancel stop = NetCancel()
|   assert_eq(stop.isCanceled(), false)
|   later ^= spawn([void]():
|   |   time.sleepMillis(100)
|   |   stop.cancel()
|   )
|   time.Instant before = time.monotonic()
|   result<TcpStream> canceled = tcp.connect("127.0.0.1", port, 0, stop)
|   assert_eq(canceled.error, "canceled")
|   same(canceled.code, sockets.Error.Canceled, 20)
|   assert(before.elapsed().millis() < 5000)
|   wait(later)?
|   assert_eq(stop.isCanceled(), true)
|   // Отменённый заранее не начинает ничего
|   same(tcp.connect("localhost", port, 1000, stop).code, sockets.Error.Canceled, 21)
|   return ok()

[result<void>]run()
|   addresses()?
|   reasons()?
|   return cancellation()

[i32]main()
|   run()? else: echo(error.error); return 1
|   echo("ok")
|   return 0
