// expect-output: ok
// IPv6 через loopback: запись адресов, сокет "::" для обоих семейств, UDP между ними. Без IPv6 в системе проверяется только запись
use
|> mono.tests
|> mono.net.tcp
|> mono.net.udp
|> mono.net.socket

[result<string>]text(string: host)
|   return ok(sockets.host(sockets.resolve(host, 80, 1)?))

[result<void>]formats()
|   assert_eq(text("::")?, "::")
|   assert_eq(text("::1")?, "::1")
|   assert_eq(text("2001:DB8:0:0:1:0:0:1")?, "2001:db8::1:0:0:1")
|   assert_eq(text("2001:db8:0:1:1:1:1:1")?, "2001:db8:0:1:1:1:1:1")
|   assert_eq(text("1:0:0:2:0:0:0:3")?, "1:0:0:2::3")
|   assert_eq(text("fe80::")?, "fe80::")
|   assert_eq(text("::ffff:10.0.200.255")?, "10.0.200.255")
|   assert_eq(text("127.0.0.1")?, "127.0.0.1")
|   NetAddress address = sockets.resolve("2001:db8::a0", 8080, 1)?
|   assert_eq(sockets.format(address), "[2001:db8::a0]:8080")
|   assert_eq(sockets.isIPv6(address), true)
|   return ok()

[result<void>]streams(array<string>: hosts)
|   TcpListener server = tcp.listen("::", 0)?
|   i32 port = server.localPort()?
|   for host in hosts
|   |   TcpStream client = tcp.connect(host, port, 2000)?
|   |   TcpStream peer = server.accept()?
|   |   assert_eq(sockets.host(client.peer()), host)
|   |   assert_eq(sockets.host(peer.peer()), host)
|   |   client.write("hi")?
|   |   assert_eq(peer.readText()?, "hi")
|   |   client.close()?
|   |   peer.close()?
|   assert_eq(tcp.listen("::", port).ok, false)
|   server.close()?
|   // "" по-прежнему только IPv4
|   TcpListener old = tcp.listen("", 0)?
|   // Windows повторяет попытку около двух секунд и только потом отдаёт отказ
|   assert(sockets.reason(tcp.connect("::1", old.localPort()?, 8000).code) == sockets.Error.Refused)
|   old.close()?
|   return ok()

[result<void>]datagrams(array<string>: hosts)
|   UdpSocket both = udp.bind("::", 0)?
|   for host in hosts
|   |   UdpSocket one = udp.bind(host, 0)?
|   |   both.setTimeout(2000)?
|   |   one.setTimeout(2000)?
|   |   one.sendTo(host, both.localPort()?, [1])?
|   |   UdpPacket packet = both.receive()?
|   |   assert_eq(sockets.format(packet.peer), sockets.format(sockets.resolve(host, one.localPort()?, 2)?))
|   |   both.sendTo(packet.peer, [2])?
|   |   UdpPacket reply = one.receive()?
|   |   assert_eq(reply.data[0]->i32, 2)
|   |   // Отправка не меняет адрес, который ей дали
|   |   assert_eq(sockets.host(packet.peer), host)
|   |   one.close()?
|   both.close()?
|   return ok()

[result<void>]run()
|   formats()?
|   result<TcpListener> probe = tcp.listen("::1", 0)
|   if !probe.ok: return ok()
|   probe.value.close()?
|   array<string> hosts = ["::1", "127.0.0.1"]
|   streams(hosts)?
|   return datagrams(hosts)

[i32]main()
|   run()? else: echo(error.error); return 1
|   echo("ok")
|   return 0
