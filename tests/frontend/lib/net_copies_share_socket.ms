// expect-output: main: socket closed
// expect-output: second got: hello
// Копия сокета в задаче закрыла и сокет в main. Раньше запись в first уходила в second: система выдала ему тот же номер
use
|> mono.net.tcp

[result<void>]run()
|   TcpListener l = tcp.listen("127.0.0.1", 0)?
|   i32 port = l.localPort()?
|   TcpStream first = tcp.connect("127.0.0.1", port)?
|   l.accept()?
|   t ^= spawn([void]():
|   |   _ ^= first.close()
|   )
|   wait(t)?
|   TcpStream second = tcp.connect("127.0.0.1", port)?
|   TcpStream peer = l.accept()?
|   result<void> wrote = first.write("for the first server")
|   echo("main: " + wrote.error)
|   second.write("hello")?
|   echo("second got: " + peer.readText()?)
|   return ok()

[void]main()
|   result<void> r = run()
|   if !r.ok: echo("failed: " + r.error)
