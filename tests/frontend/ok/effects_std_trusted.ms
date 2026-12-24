// expect: ok
// std сама объявляет эффекты своих extern, поэтому ffi и mem.unsafe наружу не выходят
use mono.net.tcp, mono.net.udp, mono.core.time

// Клиент ничего не слушает, поэтому net.listen тут нет
[result<TcpStream>]open() @effects(net.connect, state.mutate)
|   return tcp.connect("127.0.0.1", 1)

[result<i32>]read(TcpStream: s, array<u8>: buffer) @effects(net.read, state.mutate)
|   return s.read(buffer)

[result<void>]reply(UdpSocket: s, UdpPacket: p) @effects(net.write)
|   return s.sendTo(p.peer, p.data)

[result<string>]now() @effects(time.read)
|   return time.current()

[i32]main()
|   return 0
