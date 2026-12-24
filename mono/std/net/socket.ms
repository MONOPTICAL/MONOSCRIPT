comptime if target.os == "windows"
|   use mono.sys.windows.socket
comptime if target.os == "linux"
|   use mono.sys.linux.socket

[namespace]sockets
|   [result<void>]startup()
|   |   comptime if target.os == "windows"
|   |   |   array<u64> info = make<u64>(64)
|   |   |   unsafe
|   |   |   |   i32 code = netos.WSAStartup(514, data(info))
|   |   |   |   if code != 0: return err(code, "WSAStartup failed")
|   |   return ok()
|
|   [void]cleanup()
|   |   comptime if target.os == "windows"
|   |   |   unsafe
|   |   |   |   netos.WSACleanup()
|   |   return
|
|   [i32]lastError()
|   |   unsafe
|   |   |   comptime if target.os == "windows"
|   |   |   |   return netos.WSAGetLastError()
|   |   |   comptime if target.os == "linux"
|   |   |   |   return load(netos.__errno_location())
|
|   // A signal interrupted a blocking call (EINTR, WSAEINTR); the call is simply repeated
|   [i1]interrupted(i32: code) @pure
|   |   comptime if target.os == "windows"
|   |   |   return code == 10004
|   |   comptime if target.os == "linux"
|   |   |   return code == 4
|
|   // A timeout set by setTimeout expired (EAGAIN, WSAETIMEDOUT)
|   [i1]timedOut(i32: code) @pure
|   |   comptime if target.os == "windows"
|   |   |   return code == 10060
|   |   comptime if target.os == "linux"
|   |   |   return code == 11
|
|   [string]message(i32: code, string: failure) @pure
|   |   if sockets.timedOut(code): return "timed out"
|   |   return failure
|
|   // Every IPv4 address of host, in the order the resolver prefers. passive is for bind: "" means all interfaces.
|   [result<array<NetAddress>>]resolveAll(string: host, i32: port, i32: kind, i1: passive)
|   |   if port < 0 or port > 65535: return err("invalid port")
|   |   string name = host
|   |   if passive and len(name) == 0: name = "0.0.0.0"
|   |   NetAddrInfo hints = NetAddrInfo()
|   |   hints.family = 2
|   |   hints.kind = kind
|   |   if passive: hints.flags = 1
|   |   array<NetAddress> found = []
|   |   unsafe
|   |   |   ptr<NetAddrInfo> first = null
|   |   |   i32 code = netos.getaddrinfo(name, cstr(port), addr(hints), addr(first))
|   |   |   if code != 0: return err(code, "cannot resolve " + host)
|   |   |   ptr<NetAddrInfo> current = first
|   |   |   while !ptrNull(current)
|   |   |   |   NetAddrInfo entry = load(current)
|   |   |   |   // The last check only tells the verifier that the array can still grow
|   |   |   |   if !ptrNull(entry.address) and entry.length >= 16 and len(found) < 2147483647: push(found, load(entry.address))
|   |   |   |   current = entry.next
|   |   |   netos.freeaddrinfo(first)
|   |   if len(found) == 0: return err("no IPv4 address")
|   |   return ok(found)
|
|   [result<NetAddress>]resolve(string: host, i32: port, i32: kind)
|   |   array<NetAddress> found = sockets.resolveAll(host, port, kind, false)?
|   |   if len(found) == 0: return err("no IPv4 address")
|   |   return ok(found[0])
|
|   // Port of an address in host order
|   [i32]port(NetAddress: address)
|   |   unsafe
|   |   |   return netos.ntohs(address.port)->i32
|
|   // Dotted IPv4 text, "127.0.0.1"
|   [string]host(NetAddress: address)
|   |   u32 ip = 0
|   |   unsafe
|   |   |   ip = netos.ntohl(address.ip)
|   |   return cstr((ip shr 24)->i32) + "." + cstr((ip shr 16 band 255)->i32) + "." + cstr((ip shr 8 band 255)->i32) + "." + cstr((ip band 255)->i32)
|
|   // "127.0.0.1:8080"
|   [string]format(NetAddress: address)
|   |   return sockets.host(address) + ":" + cstr(sockets.port(address))

// Copies of a socket share one descriptor: closing any of them closes all, and a closed socket
// never writes into another one that got the same number from the system.
[struct]NetSocket
|   ptr<void> handle = null @private
|   // The other end: the server for connect, the client for accept
|   NetAddress remote = NetAddress()
|
|   // Descriptor for system calls, -1 if the socket is closed. It stays valid until leave
|   comptime if target.os == "linux"
|   |   [i32]enter() @private
|   |   |   unsafe
|   |   |   |   return netos.ms_handle_enter(self.handle)->i32
|   comptime if target.os == "windows"
|   |   [isize]enter() @private
|   |   |   unsafe
|   |   |   |   return netos.ms_handle_enter(self.handle)->isize
|
|   // false: somebody closed the socket meanwhile. Read lastError before it
|   [i1]leave() @private
|   |   i64 last = 0
|   |   unsafe
|   |   |   last = netos.ms_handle_leave(self.handle)
|   |   if last >= 0: self.closeRaw(last)
|   |   return last == -1
|
|   [i1]isOpen()
|   |   if self.enter() == -1: return false
|   |   return self.leave()
|
|   // Returns the error code or 0
|   [i32]closeRaw(i64: fd) @private
|   |   i32 status = 0
|   |   unsafe
|   |   |   comptime if target.os == "linux"
|   |   |   |   status = netos.close(fd->i32)
|   |   |   comptime if target.os == "windows"
|   |   |   |   status = netos.closesocket(fd->isize)
|   |   if status != 0: return sockets.lastError()
|   |   return 0
|
|   // connect and bind are separate on purpose: a client must not show net.listen in its effects
|   [result<void>]connect(string: host, i32: port, i32: kind)
|   |   array<NetAddress> found = self.prepare(host, port, kind, false)?
|   |   // A name can have several addresses: try them in order, keep the last failure
|   |   i32 code = 0
|   |   string failure = ""
|   |   for address in found
|   |   |   result<void> opened = self.connectTo(address, kind)
|   |   |   if opened.ok
|   |   |   |   self.remote = address
|   |   |   |   return ok()
|   |   |   code = opened.code
|   |   |   failure = opened.error
|   |   sockets.cleanup()
|   |   return err(code, failure)
|
|   // For kind 1 (TCP) the socket also starts to listen
|   [result<void>]bind(string: host, i32: port, i32: kind)
|   |   array<NetAddress> found = self.prepare(host, port, kind, true)?
|   |   i32 code = 0
|   |   string failure = ""
|   |   for address in found
|   |   |   result<void> opened = self.bindTo(address, kind)
|   |   |   if opened.ok: return ok()
|   |   |   code = opened.code
|   |   |   failure = opened.error
|   |   sockets.cleanup()
|   |   return err(code, failure)
|
|   // Addresses to try. After success WSAStartup is in force, after an error it is already undone
|   [result<array<NetAddress>>]prepare(string: host, i32: port, i32: kind, i1: passive) @private
|   |   if self.isOpen(): return err("socket already open")
|   |   sockets.startup()?
|   |   result<array<NetAddress>> found = sockets.resolveAll(host, port, kind, passive)
|   |   if !found.ok: sockets.cleanup()
|   |   return found
|
|   // One attempt without WSAStartup bookkeeping; on failure the descriptor is closed again
|   [result<void>]connectTo(NetAddress: address, i32: kind) @private
|   |   NetAddress target = address
|   |   unsafe
|   |   |   fd ^= netos.socket(2, kind, 0)
|   |   |   if fd == -1: return err(sockets.lastError(), "socket failed")
|   |   |   if netos.connect(fd, addr(target), 16) != 0: return self.failed(fd->i64, "connect failed")
|   |   |   self.handle = netos.ms_handle_new(fd->i64)
|   |   return ok()
|
|   [result<void>]bindTo(NetAddress: address, i32: kind) @private
|   |   NetAddress target = address
|   |   unsafe
|   |   |   fd ^= netos.socket(2, kind, 0)
|   |   |   if fd == -1: return err(sockets.lastError(), "socket failed")
|   |   |   i32 status = 0
|   |   |   // Linux keeps a closed port in TIME_WAIT; without SO_REUSEADDR a restarted server cannot bind.
|   |   |   // On Windows the same option lets another process steal the port, so it is not set there.
|   |   |   comptime if target.os == "linux"
|   |   |   |   i32 enable = 1
|   |   |   |   status = netos.setsockopt(fd, 1, 2, addr(enable), 4)
|   |   |   if status == 0: status = netos.bind(fd, addr(target), 16)
|   |   |   if status == 0 and kind == 1: status = netos.listen(fd, 128)
|   |   |   if status != 0: return self.failed(fd->i64, "bind or listen failed")
|   |   |   self.handle = netos.ms_handle_new(fd->i64)
|   |   return ok()
|
|   // Reads the error code first: closing the descriptor could replace it
|   [result<void>]failed(i64: fd, string: failure) @private
|   |   i32 code = sockets.lastError()
|   |   self.closeRaw(fd)
|   |   return err(code, failure)
|
|   [result<NetSocket>]accept()
|   |   fd ^= self.enter()
|   |   if fd == -1: return err("socket closed")
|   |   NetSocket client = NetSocket()
|   |   NetAddress peer = NetAddress()
|   |   result<void> started = sockets.startup()
|   |   i32 code = started.code
|   |   string failure = started.error
|   |   while started.ok
|   |   |   unsafe
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   u32 size = 16
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   i32 size = 16
|   |   |   |   opened ^= netos.accept(fd, addr(peer), addr(size))
|   |   |   |   if opened != -1
|   |   |   |   |   client.handle = netos.ms_handle_new(opened->i64)
|   |   |   |   |   client.remote = peer
|   |   |   |   |   self.leave()
|   |   |   |   |   return ok(client)
|   |   |   code = sockets.lastError()
|   |   |   if !sockets.interrupted(code)
|   |   |   |   sockets.cleanup()
|   |   |   |   failure = sockets.message(code, "accept failed")
|   |   |   |   break
|   |   if !self.leave(): return err("socket closed")
|   |   return err(code, failure)
|
|   // Number of bytes read; 0 means the peer closed the connection
|   [result<i32>]read(array<u8>: buffer)
|   |   fd ^= self.enter()
|   |   if fd == -1: return err("socket closed")
|   |   i64 n = 0
|   |   i32 code = 0
|   |   while len(buffer) > 0
|   |   |   unsafe
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   n = netos.recv(fd, data(buffer), len(buffer)->usize, 0)->i64
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   n = netos.recv(fd, data(buffer), len(buffer), 0)->i64
|   |   |   if n >= 0: break
|   |   |   code = sockets.lastError()
|   |   |   if !sockets.interrupted(code): break
|   |   if !self.leave() and n <= 0: return err("socket closed")
|   |   if n < 0: return err(code, sockets.message(code, "recv failed"))
|   |   return ok(n->i32)
|
|   [result<void>]write(array<u8>: buffer)
|   |   fd ^= self.enter()
|   |   if fd == -1: return err("socket closed")
|   |   i32 sent = 0
|   |   i32 code = 0
|   |   string failure = ""
|   |   while sent >= 0 and sent < len(buffer)
|   |   |   i64 n = 0
|   |   |   unsafe
|   |   |   |   ptr<u8> start = ptrAdd(data(buffer), sent)
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   // MSG_NOSIGNAL: a closed peer gives EPIPE instead of killing the process with SIGPIPE
|   |   |   |   |   n = netos.send(fd, start, (len(buffer) - sent)->usize, 16384)->i64
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   n = netos.send(fd, start, len(buffer) - sent, 0)->i64
|   |   |   if n > 0: sent += n->i32
|   |   |   else if n == 0
|   |   |   |   failure = "send made no progress"
|   |   |   |   break
|   |   |   else
|   |   |   |   code = sockets.lastError()
|   |   |   |   if !sockets.interrupted(code)
|   |   |   |   |   failure = sockets.message(code, "send failed")
|   |   |   |   |   break
|   |   if !self.leave() and sent != len(buffer): return err("socket closed")
|   |   if len(failure) > 0: return err(code, failure)
|   |   // The count comes from the system, so it is checked before the write is called complete
|   |   if sent != len(buffer): return err("send reported a wrong size")
|   |   return ok()
|
|   // One datagram
|   [result<void>]sendTo(NetAddress: peer, array<u8>: buffer)
|   |   fd ^= self.enter()
|   |   if fd == -1: return err("socket closed")
|   |   NetAddress target = peer
|   |   i64 n = 0
|   |   i32 code = 0
|   |   while true
|   |   |   unsafe
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   n = netos.sendto(fd, data(buffer), len(buffer)->usize, 0, addr(target), 16)->i64
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   n = netos.sendto(fd, data(buffer), len(buffer), 0, addr(target), 16)->i64
|   |   |   if n >= 0: break
|   |   |   code = sockets.lastError()
|   |   |   if !sockets.interrupted(code): break
|   |   if !self.leave() and n < 0: return err("socket closed")
|   |   if n < 0: return err(code, sockets.message(code, "sendto failed"))
|   |   if n != len(buffer): return err("incomplete datagram")
|   |   return ok()
|
|   // One datagram; writes its sender to peer and returns the size
|   [result<i32>]receiveFrom(array<u8>: buffer, NetAddress: peer)
|   |   fd ^= self.enter()
|   |   if fd == -1: return err("socket closed")
|   |   i64 n = 0
|   |   i32 code = 0
|   |   while true
|   |   |   unsafe
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   u32 size = 16
|   |   |   |   |   n = netos.recvfrom(fd, data(buffer), len(buffer)->usize, 0, addr(peer), addr(size))->i64
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   i32 size = 16
|   |   |   |   |   n = netos.recvfrom(fd, data(buffer), len(buffer), 0, addr(peer), addr(size))->i64
|   |   |   if n >= 0: break
|   |   |   code = sockets.lastError()
|   |   |   if !sockets.interrupted(code): break
|   |   if !self.leave() and n <= 0: return err("socket closed")
|   |   if n < 0: return err(code, sockets.message(code, "recvfrom failed"))
|   |   if n > len(buffer): return err("recvfrom reported a wrong size")
|   |   return ok(n->i32)
|
|   // Limits how long one read or write waits; 0 waits forever. An expired wait is an error "timed out".
|   [result<void>]setTimeout(i32: milliseconds)
|   |   if milliseconds < 0: return err("invalid timeout")
|   |   fd ^= self.enter()
|   |   if fd == -1: return err("socket closed")
|   |   i32 status = 0
|   |   unsafe
|   |   |   comptime if target.os == "linux"
|   |   |   |   NetTimeval value = NetTimeval()
|   |   |   |   value.seconds = (milliseconds / 1000)->i64
|   |   |   |   value.microseconds = ((milliseconds % 1000) * 1000)->i64
|   |   |   |   status = netos.setsockopt(fd, 1, 20, addr(value), 16)
|   |   |   |   if status == 0: status = netos.setsockopt(fd, 1, 21, addr(value), 16)
|   |   |   comptime if target.os == "windows"
|   |   |   |   u32 value = milliseconds->u32
|   |   |   |   status = netos.setsockopt(fd, 65535, 4102, addr(value), 4)
|   |   |   |   if status == 0: status = netos.setsockopt(fd, 65535, 4101, addr(value), 4)
|   |   return self.finished(status, "setsockopt failed")
|
|   // Tells the peer no more data will come; reading still works
|   [result<void>]shutdownWrite()
|   |   fd ^= self.enter()
|   |   if fd == -1: return err("socket closed")
|   |   i32 status = 0
|   |   unsafe
|   |   |   status = netos.shutdown(fd, 1)
|   |   return self.finished(status, "shutdown failed")
|
|   // leave for calls that only report success
|   [result<void>]finished(i32: status, string: failure) @private
|   |   i32 code = 0
|   |   if status != 0: code = sockets.lastError()
|   |   self.leave()
|   |   if status != 0: return err(code, failure)
|   |   return ok()
|
|   [result<i32>]localPort()
|   |   fd ^= self.enter()
|   |   if fd == -1: return err("socket closed")
|   |   NetAddress address = NetAddress()
|   |   comptime if target.os == "linux"
|   |   |   u32 size = 16
|   |   comptime if target.os == "windows"
|   |   |   i32 size = 16
|   |   i32 status = 0
|   |   unsafe
|   |   |   status = netos.getsockname(fd, addr(address), addr(size))
|   |   self.finished(status, "getsockname failed")?
|   |   return ok(sockets.port(address))
|
|   // Closes every copy of this socket. A read or accept that waits in another task returns "socket closed"
|   [result<void>]close()
|   |   i64 fd = 0
|   |   unsafe
|   |   |   fd = netos.ms_handle_close(self.handle)
|   |   if fd == -1: return ok()
|   |   i32 code = 0
|   |   if fd >= 0: code = self.closeRaw(fd)
|   |   sockets.cleanup()
|   |   if code != 0: return err(code, "close failed")
|   |   return ok()
