use mono.net.socket

[struct]UdpPacket
|   array<u8> data = []
|   // Sender; sockets.format(packet.peer) gives "ip:port"
|   NetAddress peer = NetAddress()

[struct]UdpSocket
|   NetSocket socket = NetSocket()
|
|   [result<i32>]localPort()
|   |   return self.socket.localPort()
|
|   // Limits how long receive waits; 0 waits forever
|   [result<void>]setTimeout(i32: milliseconds)
|   |   return self.socket.setTimeout(milliseconds)
|
|   [result<void>]close()
|   |   return self.socket.close()
|
|   [result<void>]sendTo(NetAddress: peer, array<u8>: buffer)
|   |   if self.socket.fd == -1: return err("socket closed")
|   |   if len(buffer) > 65507: return err("datagram too large")
|   |   NetAddress target = peer
|   |   while true
|   |   |   unsafe
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   isize n = netos.sendto(self.socket.fd, data(buffer), len(buffer)->usize, 0, addr(target), 16)
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   i32 n = netos.sendto(self.socket.fd, data(buffer), len(buffer), 0, addr(target), 16)
|   |   |   |   if n >= 0
|   |   |   |   |   if n != len(buffer): return err("incomplete datagram")
|   |   |   |   |   return ok()
|   |   |   i32 code = sockets.lastError()
|   |   |   if !sockets.interrupted(code): return err(code, sockets.message(code, "sendto failed"))
|   |   return err("unreachable")
|
|   // Resolves host on every call; for many packets resolve once with sockets.resolve and send to the address
|   [result<void>]sendTo(string: host, i32: port, array<u8>: buffer)
|   |   if self.socket.fd == -1: return err("socket closed")
|   |   NetAddress peer = sockets.resolve(host, port, 2)?
|   |   return self.sendTo(peer, buffer)
|
|   [result<UdpPacket>]receive()
|   |   if self.socket.fd == -1: return err("socket closed")
|   |   UdpPacket packet = UdpPacket()
|   |   NetAddress peer = NetAddress()
|   |   array<u8> buffer = make<u8>(65535)
|   |   while true
|   |   |   unsafe
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   u32 size = 16
|   |   |   |   |   isize n = netos.recvfrom(self.socket.fd, data(buffer), 65535, 0, addr(peer), addr(size))
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   i32 size = 16
|   |   |   |   |   i32 n = netos.recvfrom(self.socket.fd, data(buffer), 65535, 0, addr(peer), addr(size))
|   |   |   |   if n >= 0
|   |   |   |   |   resize(buffer, n->i32)
|   |   |   |   |   packet.data = buffer
|   |   |   |   |   packet.peer = peer
|   |   |   |   |   return ok(packet)
|   |   |   i32 code = sockets.lastError()
|   |   |   if !sockets.interrupted(code): return err(code, sockets.message(code, "recvfrom failed"))
|   |   return err("unreachable")

[namespace]udp
|   // host "" binds all interfaces, port 0 picks a free port
|   [result<UdpSocket>]bind(string: host, i32: port)
|   |   UdpSocket bound = UdpSocket()
|   |   bound.socket.open(host, port, 2, true)?
|   |   return ok(bound)
