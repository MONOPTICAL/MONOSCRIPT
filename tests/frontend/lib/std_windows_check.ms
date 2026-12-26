// target: windows
// expect: ok
// Ветки comptime if target.os == "windows" в stdlib проверяются на любом хосте
use
|> mono.net.tcp
|> mono.net.udp
|> mono.net.socket
|> mono.core.time
|> mono.core.strings
|> mono.core.fs
|> mono.core.path
|> mono.log

[result<void>]touch()
|   TcpListener server = tcp.listen("", 0)?
|   TcpStream client = tcp.connect("localhost", server.localPort()?)?
|   client.setTimeout(10)?
|   client.write("x")?
|   _ ^= client.readText()
|   _ ^= tcp.connect("::1", 9, 10)
|   _ ^= client.readLine()
|   client.shutdownWrite()?
|   echo(sockets.format(client.peer()))
|   UdpSocket socket = udp.bind("", 0)?
|   socket.sendTo("127.0.0.1", 9, [1])?
|   _ ^= socket.receive()
|   echo(time.utc()?)
|   time.sleep(0)
|   time.sleepMillis(1)
|   log.create().info(time.now().rfc3339()?)
|   return ok()

[i32]main()
|   _ ^= touch()
|   return 0
