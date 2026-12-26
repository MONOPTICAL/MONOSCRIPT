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
|   |   if !self.socket.isOpen(): return err(sockets.closedCode(), "socket closed")
|   |   if len(buffer) > 65507: return err(sockets.invalidCode(), "datagram too large")
|   |   return self.socket.sendTo(peer, buffer)
|
|   // Resolves host on every call; for many packets resolve once with sockets.resolve and send to the address
|   [result<void>]sendTo(string: host, i32: port, array<u8>: buffer)
|   |   if !self.socket.isOpen(): return err(sockets.closedCode(), "socket closed")
|   |   // IPv4 first: a lost datagram does not tell that nobody listens on the other address
|   |   return self.sendTo(sockets.resolve(host, port, 2)?, buffer)
|
|   [result<UdpPacket>]receive()
|   |   UdpPacket packet = UdpPacket()
|   |   array<u8> buffer = make<u8>(65535)
|   |   i32 received = self.socket.receiveFrom(buffer, packet.peer)?
|   |   if received >= 0 and received <= len(buffer): resize(buffer, received)
|   |   packet.data = buffer
|   |   return ok(packet)

[namespace]udp
|   // host "" binds all IPv4 interfaces, "::" all IPv4 and IPv6 ones, port 0 picks a free port
|   [result<UdpSocket>]bind(string: host, i32: port)
|   |   UdpSocket bound = UdpSocket()
|   |   bound.socket.bind(host, port, 2)?
|   |   return ok(bound)
