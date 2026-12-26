// expect-output: accept: socket closed
// expect-output: read: socket closed
// expect-output: receive: socket closed
// close будит задачу, которая ждёт на этом же сокете, и она получает ошибку, а не чужие данные
use
|> mono.net.tcp
|> mono.net.udp
|> mono.core.time

[result<void>]run()
|   TcpListener l = tcp.listen("127.0.0.1", 0)?
|   TcpStream client = tcp.connect("127.0.0.1", l.localPort()?)?
|   TcpStream server = l.accept()?
|   UdpSocket u = udp.bind("127.0.0.1", 0)?
|   task<string> a = spawn([string]():
|   |   r ^= l.accept()
|   |   return "accept: " + r.error
|   )
|   task<string> b = spawn([string]():
|   |   r ^= server.readText()
|   |   return "read: " + r.error
|   )
|   task<string> c = spawn([string]():
|   |   r ^= u.receive()
|   |   return "receive: " + r.error
|   )
|   time.sleep(1)
|   l.close()?
|   server.close()?
|   u.close()?
|   echo(wait(a)?)
|   echo(wait(b)?)
|   echo(wait(c)?)
|   client.close()?
|   return ok()

[void]main()
|   result<void> r = run()
|   if !r.ok: echo("failed: " + r.error)
