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
|   |   |   |   if !ptrNull(entry.address) and entry.length >= 16: push(found, load(entry.address))
|   |   |   |   current = entry.next
|   |   |   netos.freeaddrinfo(first)
|   |   if len(found) == 0: return err("no IPv4 address")
|   |   return ok(found)
|
|   [result<NetAddress>]resolve(string: host, i32: port, i32: kind)
|   |   array<NetAddress> found = sockets.resolveAll(host, port, kind, false)?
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

[struct]NetSocket
|   comptime if target.os == "linux"
|   |   i32 fd = -1
|   comptime if target.os == "windows"
|   |   isize fd = -1
|   // The other end: the server for connect, the client for accept
|   NetAddress remote = NetAddress()
|
|   [result<void>]open(string: host, i32: port, i32: kind, i1: server)
|   |   if self.fd != -1: return err("socket already open")
|   |   sockets.startup()?
|   |   result<array<NetAddress>> found = sockets.resolveAll(host, port, kind, server)
|   |   if !found.ok
|   |   |   sockets.cleanup()
|   |   |   return err(found.code, found.error)
|   |   // A name can have several addresses: try them in order, keep the last failure
|   |   i32 code = 0
|   |   string failure = ""
|   |   for address in found.value
|   |   |   result<void> opened = self.openAt(address, kind, server)
|   |   |   if opened.ok
|   |   |   |   if !server: self.remote = address
|   |   |   |   return ok()
|   |   |   code = opened.code
|   |   |   failure = opened.error
|   |   sockets.cleanup()
|   |   return err(code, failure)
|
|   // One attempt without WSAStartup bookkeeping; on failure the descriptor is closed again
|   [result<void>]openAt(NetAddress: address, i32: kind, i1: server)
|   |   NetAddress target = address
|   |   unsafe
|   |   |   self.fd = netos.socket(2, kind, 0)
|   |   |   if self.fd == -1: return err(sockets.lastError(), "socket failed")
|   |   |   i32 status = 0
|   |   |   if server
|   |   |   |   // Linux keeps a closed port in TIME_WAIT; without SO_REUSEADDR a restarted server cannot bind.
|   |   |   |   // On Windows the same option lets another process steal the port, so it is not set there.
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   i32 enable = 1
|   |   |   |   |   status = netos.setsockopt(self.fd, 1, 2, addr(enable), 4)
|   |   |   |   if status == 0: status = netos.bind(self.fd, addr(target), 16)
|   |   |   |   if status == 0 and kind == 1: status = netos.listen(self.fd, 128)
|   |   |   else
|   |   |   |   status = netos.connect(self.fd, addr(target), 16)
|   |   |   if status != 0
|   |   |   |   i32 failure = sockets.lastError()
|   |   |   |   self.closeFd()
|   |   |   |   if server: return err(failure, "bind or listen failed")
|   |   |   |   return err(failure, "connect failed")
|   |   return ok()
|
|   // Limits how long one read or write waits; 0 waits forever. An expired wait is an error "timed out".
|   [result<void>]setTimeout(i32: milliseconds)
|   |   if self.fd == -1: return err("socket closed")
|   |   if milliseconds < 0: return err("invalid timeout")
|   |   unsafe
|   |   |   comptime if target.os == "linux"
|   |   |   |   NetTimeval value = NetTimeval()
|   |   |   |   value.seconds = (milliseconds / 1000)->i64
|   |   |   |   value.microseconds = ((milliseconds % 1000) * 1000)->i64
|   |   |   |   if netos.setsockopt(self.fd, 1, 20, addr(value), 16) != 0: return err(sockets.lastError(), "setsockopt failed")
|   |   |   |   if netos.setsockopt(self.fd, 1, 21, addr(value), 16) != 0: return err(sockets.lastError(), "setsockopt failed")
|   |   |   comptime if target.os == "windows"
|   |   |   |   u32 value = milliseconds->u32
|   |   |   |   if netos.setsockopt(self.fd, 65535, 4102, addr(value), 4) != 0: return err(sockets.lastError(), "setsockopt failed")
|   |   |   |   if netos.setsockopt(self.fd, 65535, 4101, addr(value), 4) != 0: return err(sockets.lastError(), "setsockopt failed")
|   |   return ok()
|
|   // Tells the peer no more data will come; reading still works
|   [result<void>]shutdownWrite()
|   |   if self.fd == -1: return err("socket closed")
|   |   unsafe
|   |   |   if netos.shutdown(self.fd, 1) != 0: return err(sockets.lastError(), "shutdown failed")
|   |   return ok()
|
|   [result<i32>]localPort()
|   |   if self.fd == -1: return err("socket closed")
|   |   NetAddress address = NetAddress()
|   |   comptime if target.os == "linux"
|   |   |   u32 size = 16
|   |   comptime if target.os == "windows"
|   |   |   i32 size = 16
|   |   unsafe
|   |   |   if netos.getsockname(self.fd, addr(address), addr(size)) != 0: return err(sockets.lastError(), "getsockname failed")
|   |   return ok(sockets.port(address))
|
|   // Closes the descriptor only; returns the error code or 0
|   [i32]closeFd()
|   |   if self.fd == -1: return 0
|   |   i32 status = 0
|   |   unsafe
|   |   |   comptime if target.os == "linux"
|   |   |   |   status = netos.close(self.fd)
|   |   |   comptime if target.os == "windows"
|   |   |   |   status = netos.closesocket(self.fd)
|   |   self.fd = -1
|   |   if status != 0: return sockets.lastError()
|   |   return 0
|
|   [result<void>]close()
|   |   if self.fd == -1: return ok()
|   |   i32 code = self.closeFd()
|   |   sockets.cleanup()
|   |   if code != 0: return err(code, "close failed")
|   |   return ok()
