// expect-output: ok
// UDP через loopback: адрес отправителя, ответ на него, таймаут приёма
use
|> mono.tests
|> mono.net.udp
|> mono.net.socket

[result<void>]run()
|   UdpSocket a = udp.bind("", 0)?
|   UdpSocket b = udp.bind("127.0.0.1", 0)?
|   i32 portA = a.localPort()?
|   NetAddress target = sockets.resolve("127.0.0.1", b.localPort()?, 2)?
|   assert_eq(sockets.port(target), b.localPort()?)
|
|   array<u8> message = [42, 0, 255]
|   a.sendTo(target, message)?
|   UdpPacket packet = b.receive()?
|   assert_eq(sockets.format(packet.peer), "127.0.0.1:" + cstr(portA))
|   assert_eq(len(packet.data), 3)
|   assert_eq(packet.data[2]->i32, 255)
|
|   b.sendTo(packet.peer, [7])?
|   UdpPacket reply = a.receive()?
|   assert_eq(reply.data[0]->i32, 7)
|
|   a.setTimeout(50)?
|   result<UdpPacket> nothing = a.receive()
|   assert_eq(nothing.ok, false)
|   assert_eq(nothing.error, "timed out")
|
|   a.close()?
|   b.close()?
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   echo("ok")
|   return 0
