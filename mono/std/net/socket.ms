use mono.core.strings
comptime if target.os == "windows"
|   use mono.sys.windows.socket
comptime if target.os == "linux"
|   use mono.sys.linux.socket

// Addresses, name lookup and error codes, common to tcp, udp and http
[namespace]sockets
|   // Prepares sockets on Windows and does nothing on Linux. The library calls it itself
|   [result<void>]startup()
|   |   comptime if target.os == "windows"
|   |   |   array<u64> info = make<u64>(64)
|   |   |   unsafe
|   |   |   |   i32 code = netos.WSAStartup(514, data(info))
|   |   |   |   if code != 0: return err(code, "WSAStartup failed")
|   |   return ok()
|
|   // The opposite of startup. The library calls it itself
|   [void]cleanup()
|   |   comptime if target.os == "windows"
|   |   |   unsafe
|   |   |   |   netos.WSACleanup()
|   |   return
|
|   // The system code of the last failed call in this thread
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
|   // What went wrong, the same on every system. The code comes from any failed call of tcp, udp or sockets
|   [enum]Error
|   |   Other
|   |   TimedOut        // the limit of connect, resolve or setTimeout, or the system gave up waiting
|   |   Canceled        // NetCancel.cancel
|   |   Unresolved      // the name server does not know the name or does not answer
|   |   Refused         // nobody listens on this port
|   |   Unreachable     // no route, or no such address family here
|   |   Reset           // the connection broke
|   |   Ended           // the peer closed the connection before the requested data arrived
|   |   Closed          // the socket was closed on this side
|   |   InUse           // the port is busy
|   |   Denied          // the system forbids it, for example a port below 1024
|   |   Invalid         // a bad argument, nothing was sent
|
|   // The meaning of an error code
|   [Error]reason(i32: code) @pure
|   |   if code == 0: return Error.Other
|   |   comptime if target.os == "windows"
|   |   |   if code == 10060: return Error.TimedOut
|   |   |   if code == 10103: return Error.Canceled
|   |   |   if code >= 11001 and code <= 11004: return Error.Unresolved
|   |   |   if code == 10061: return Error.Refused
|   |   |   if code == 10047 or code == 10049 or code == 10050 or code == 10051 or code == 10065: return Error.Unreachable
|   |   |   if code == 10053 or code == 10054 or code == 10058: return Error.Reset
|   |   |   if code == 10048: return Error.InUse
|   |   |   if code == 10013: return Error.Denied
|   |   comptime if target.os == "linux"
|   |   |   if code == 11 or code == 110: return Error.TimedOut
|   |   |   if code == 125: return Error.Canceled
|   |   |   if code < 0: return Error.Unresolved
|   |   |   if code == 111: return Error.Refused
|   |   |   if code == 97 or code == 99 or code == 100 or code == 101 or code == 113: return Error.Unreachable
|   |   |   if code == 32 or code == 103 or code == 104: return Error.Reset
|   |   |   if code == 98: return Error.InUse
|   |   |   if code == 1 or code == 13: return Error.Denied
|   |   if code == sockets.endedCode(): return Error.Ended
|   |   if code == sockets.closedCode(): return Error.Closed
|   |   if code == sockets.invalidCode(): return Error.Invalid
|   |   return Error.Other
|
|   // A moment after which a wait must end, 0 for no limit. Only the functions of mono.net understand this number
|   [i64]deadline(i32: milliseconds)
|   |   unsafe
|   |   |   return netos.ms_connect_deadline(milliseconds)
|
|   // Another copy of the socket whose raw() this is. It has no remote address
|   [NetSocket]shared(ptr<void>: handle)
|   |   NetSocket socket = NetSocket()
|   |   socket.handle = handle
|   |   return socket
|
|   // Codes for failures that the system did not report itself: ENODATA, EBADF, EINVAL and their Windows relatives
|   [i32]endedCode() @pure
|   |   comptime if target.os == "windows"
|   |   |   return 10101
|   |   comptime if target.os == "linux"
|   |   |   return 61
|
|   // The code of an operation on a socket that was closed on this side
|   [i32]closedCode() @pure
|   |   comptime if target.os == "windows"
|   |   |   return 10038
|   |   comptime if target.os == "linux"
|   |   |   return 9
|
|   // The code of a wrong argument
|   [i32]invalidCode() @pure
|   |   comptime if target.os == "windows"
|   |   |   return 10022
|   |   comptime if target.os == "linux"
|   |   |   return 22
|
|   // A timeout set by setTimeout expired (EAGAIN, WSAETIMEDOUT)
|   [i1]timedOut(i32: code) @pure
|   |   comptime if target.os == "windows"
|   |   |   return code == 10060
|   |   comptime if target.os == "linux"
|   |   |   return code == 11
|
|   // A nonblocking connect has started and goes on (EINPROGRESS, WSAEWOULDBLOCK)
|   [i1]connecting(i32: code) @private @pure
|   |   comptime if target.os == "windows"
|   |   |   return code == 10035
|   |   comptime if target.os == "linux"
|   |   |   return code == 115
|
|   // The number of the IPv6 address family
|   [i32]family6() @private @pure
|   |   comptime if target.os == "windows"
|   |   |   return 23
|   |   comptime if target.os == "linux"
|   |   |   return 10
|
|   // Whether this is an IPv6 address
|   [i1]isIPv6(NetAddress: address) @pure
|   |   return address.family->i32 == sockets.family6()
|
|   // An IPv4 address written as IPv6, ::ffff:1.2.3.4, becomes a plain IPv4 address
|   [void]unmap(NetAddress: address) @private
|   |   if !sockets.isIPv6(address): return
|   |   if address.ip6a != 0 or address.ip6b != 0: return
|   |   unsafe
|   |   |   if netos.ntohl(address.ip6c) != 65535: return
|   |   address.family = 2
|   |   address.ip = address.ip6d
|   |   address.ip6c = 0
|   |   address.ip6d = 0
|   |   address.scope = 0
|
|   // The opposite of unmap, in a new record: an IPv6 socket accepts only IPv6 addresses
|   [NetAddress]mapped(NetAddress: address) @private
|   |   if sockets.isIPv6(address): return address
|   |   NetAddress wide = NetAddress()
|   |   wide.family = sockets.family6()->u16
|   |   wide.port = address.port
|   |   unsafe
|   |   |   wide.ip6c = netos.ntohl(65535)
|   |   wide.ip6d = address.ip
|   |   return wide
|
|   // IPv4 addresses before IPv6 ones. Used where nothing tells that the first address was a wrong choice
|   [array<NetAddress>]ipv4First(array<NetAddress>: found) @private
|   |   array<NetAddress> sorted = []
|   |   for address in found
|   |   |   if !sockets.isIPv6(address): push(sorted, address)
|   |   for address in found
|   |   |   // The size check only tells the verifier that the array can still grow
|   |   |   if sockets.isIPv6(address) and len(sorted) < 2147483647: push(sorted, address)
|   |   return sorted
|
|   // The text for an error code: "timed out", "canceled", or failure for everything else
|   [string]message(i32: code, string: failure) @pure
|   |   if sockets.timedOut(code): return "timed out"
|   |   if sockets.reason(code) == Error.Canceled: return "canceled"
|   |   return failure
|
|   // Every IPv4 and IPv6 address of host, in the order the resolver prefers.
|   // passive is for bind: "" means all IPv4 interfaces, and IPv4 addresses come first.
|   [result<array<NetAddress>>]resolveAll(string: host, i32: port, i32: kind, i1: passive)
|   |   string name = host
|   |   if passive and len(name) == 0: name = "0.0.0.0"
|   |   unsafe
|   |   |   array<NetAddress> found = sockets.lookup(name, port, kind, false, 0, null)?
|   |   |   if passive: return ok(sockets.ipv4First(found))
|   |   |   return ok(found)
|
|   // numeric: host is an address and no name server is asked. deadline is from ms_connect_deadline, 0 for no limit
|   [result<array<NetAddress>>]lookup(string: host, i32: port, i32: kind, i1: numeric, i64: deadline, ptr<void>: cancel) @private
|   |   if port < 0 or port > 65535: return err(sockets.invalidCode(), "invalid port")
|   |   array<NetAddress> found = []
|   |   unsafe
|   |   |   ptr<void> search = netos.ms_lookup_new(host, port, kind, numeric->i32)
|   |   |   i32 code = netos.ms_lookup_run(search, deadline, cancel)
|   |   |   while code == 0
|   |   |   |   NetAddress next = NetAddress()
|   |   |   |   if netos.ms_lookup_next(search, addr(next), 28) == 0: break
|   |   |   |   sockets.unmap(next)
|   |   |   |   // The check only tells the verifier that the array can still grow
|   |   |   |   if len(found) < 2147483647: push(found, next)
|   |   |   netos.ms_lookup_free(search)
|   |   |   if code != 0: return err(code, sockets.message(code, "cannot resolve " + host))
|   |   if len(found) == 0: return err("no address for " + host)
|   |   return ok(found)
|
|   // One address: IPv4 if host has it, otherwise IPv6
|   [result<NetAddress>]resolve(string: host, i32: port, i32: kind)
|   |   return sockets.resolve(host, port, kind, 0)
|
|   // Gives up after so many milliseconds, 0 leaves the limit to the system
|   [result<NetAddress>]resolve(string: host, i32: port, i32: kind, i32: milliseconds)
|   |   if milliseconds < 0: return err(sockets.invalidCode(), "invalid timeout")
|   |   unsafe
|   |   |   i64 deadline = netos.ms_connect_deadline(milliseconds)
|   |   |   array<NetAddress> found = sockets.ipv4First(sockets.lookup(host, port, kind, false, deadline, null)?)
|   |   |   if len(found) == 0: return err("no address for " + host)
|   |   |   return ok(found[0])
|
|   // "127.0.0.1:80" or "[::1]:80". The host must be an address: no name server is asked
|   [result<NetAddress>]parse(string: text)
|   |   HostPort parts = sockets.split(text)?
|   |   unsafe
|   |   |   array<NetAddress> found = sockets.lookup(parts.host, parts.port, 1, true, 0, null)?
|   |   |   if len(found) == 0: return err("no address for " + text)
|   |   |   return ok(found[0])
|
|   // Host and port, both required: "example.org:80", "[::1]:80". The host goes to tcp.connect as it is, without brackets
|   [struct]HostPort
|   |   string host = ""
|   |   i32 port = 0
|
|   // Takes "host:port" apart without asking a name server. The text without a port is an error
|   [result<HostPort>]split(string: text)
|   |   i32 colon = -1
|   |   for i in range(len(text))
|   |   |   if text[i] == ':': colon = i
|   |   if colon < 0 or colon >= len(text): return err(sockets.invalidCode(), "no port in address")
|   |   HostPort parts = HostPort()
|   |   parts.host = strings.substr(text, 0, colon)
|   |   i32 size = len(parts.host)
|   |   if size >= 2 and strings.startsWith(parts.host, "[") and strings.endsWith(parts.host, "]")
|   |   |   parts.host = strings.substr(parts.host, 1, size - 2)
|   |   |   if strings.indexOf(parts.host, ":") < 0: return err(sockets.invalidCode(), "invalid IPv6 address")
|   |   else if strings.indexOf(parts.host, ":") >= 0: return err(sockets.invalidCode(), "IPv6 address needs brackets")
|   |   if strings.indexOf(parts.host, "[") >= 0 or strings.indexOf(parts.host, "]") >= 0: return err(sockets.invalidCode(), "invalid host")
|   |   i32 digits = len(text) - colon - 1
|   |   if digits < 1 or digits > 5: return err(sockets.invalidCode(), "invalid port")
|   |   for i in range(colon + 1, len(text))
|   |   |   if text[i] < '0' or text[i] > '9': return err(sockets.invalidCode(), "invalid port")
|   |   |   parts.port = parts.port * 10 + (text[i]->i32 - 48)
|   |   if parts.port > 65535: return err(sockets.invalidCode(), "invalid port")
|   |   return ok(parts)
|
|   // The opposite of split: adds brackets to an IPv6 address
|   [string]join(string: host, i32: port)
|   |   if strings.indexOf(host, ":") >= 0: return "[" + host + "]:" + cstr(port)
|   |   return host + ":" + cstr(port)
|
|   // Port of an address in host order
|   [i32]port(NetAddress: address)
|   |   unsafe
|   |   |   return netos.ntohs(address.port)->i32
|
|   // "0" to "ffff"
|   [string]hex(i32: group) @private @pure
|   |   string digits = "0123456789abcdef"
|   |   string text = ""
|   |   for i in range(4)
|   |   |   i32 digit = group shr (12 - i * 4) band 15
|   |   |   if digit != 0 or len(text) > 0 or i == 3: text += digits[digit]
|   |   return text
|
|   // RFC 5952: lower case, the longest run of zero groups becomes ::
|   [string]host6(NetAddress: address) @private
|   |   array<i32> groups = []
|   |   array<u32> parts = [address.ip6a, address.ip6b, address.ip6c, address.ip6d]
|   |   for part in parts
|   |   |   u32 two = 0
|   |   |   unsafe
|   |   |   |   two = netos.ntohl(part)
|   |   |   push(groups, (two shr 16)->i32)
|   |   |   push(groups, (two band 65535)->i32)
|   |   i32 start = -1
|   |   i32 longest = 1          // a single zero group stays as it is
|   |   i32 run = 0
|   |   for i in range(8)
|   |   |   if groups[i] == 0: run += 1
|   |   |   else: run = 0
|   |   |   if run > longest
|   |   |   |   longest = run
|   |   |   |   start = i - run + 1
|   |   string text = ""
|   |   for i in range(8)
|   |   |   if start >= 0 and i >= start and i < start + longest
|   |   |   |   if i == start: text += "::"
|   |   |   else
|   |   |   |   if i > 0 and (start < 0 or i != start + longest): text += ":"
|   |   |   |   text += sockets.hex(groups[i])
|   |   if address.scope != 0: text += "%" + cstr(address.scope)
|   |   return text
|
|   // "127.0.0.1" or "::1"
|   [string]host(NetAddress: address)
|   |   if sockets.isIPv6(address): return sockets.host6(address)
|   |   u32 ip = 0
|   |   unsafe
|   |   |   ip = netos.ntohl(address.ip)
|   |   return cstr((ip shr 24)->i32) + "." + cstr((ip shr 16 band 255)->i32) + "." + cstr((ip shr 8 band 255)->i32) + "." + cstr((ip band 255)->i32)
|
|   // "127.0.0.1:8080" or "[::1]:8080"
|   [string]format(NetAddress: address)
|   |   if sockets.isIPv6(address): return "[" + sockets.host(address) + "]:" + cstr(sockets.port(address))
|   |   return sockets.host(address) + ":" + cstr(sockets.port(address))

// Lets another task stop a lookup or a connection attempt. Copies, including those in tasks, share one state.
// A canceled object stays canceled. To stop a read or an accept, close the socket
[struct]NetCancel
|   ptr<void> flag = null @private
|
|   // A new object that is not canceled
|   [void]init()
|   |   unsafe
|   |   |   self.flag = netos.ms_cancel_new()
|
|   // Stops the operations that were given this object, now and later
|   [void]cancel()
|   |   unsafe
|   |   |   netos.ms_cancel_set(self.flag)
|
|   // The shared state for native functions of mono.net
|   [ptr<void>]raw()
|   |   return self.flag
|
|   // Whether cancel was called on this object or its copy
|   [i1]isCanceled()
|   |   unsafe
|   |   |   return netos.ms_cancel_get(self.flag) != 0

// Copies of a socket share one descriptor: closing any of them closes all, and a closed socket
// never writes into another one that got the same number from the system.
[struct]NetSocket
|   ptr<void> handle = null @private
|   // The other end: the server for connect, the client for accept
|   NetAddress remote = NetAddress()
|   i1 wide = false @private       // an IPv6 socket: IPv4 peers need sockets.mapped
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
|   // Whether the socket is still open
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
|   |   unsafe
|   |   |   return self.connectBy(host, port, kind, 0, null)
|
|   // milliseconds limits the DNS lookup and all attempts together, 0 leaves the limit to the system
|   [result<void>]connect(string: host, i32: port, i32: kind, i32: milliseconds)
|   |   if milliseconds < 0: return err(sockets.invalidCode(), "invalid timeout")
|   |   unsafe
|   |   |   return self.connectBy(host, port, kind, netos.ms_connect_deadline(milliseconds), null)
|
|   // The same, but stop.cancel() in another task ends it with the error "canceled"
|   [result<void>]connect(string: host, i32: port, i32: kind, i32: milliseconds, NetCancel: stop)
|   |   if milliseconds < 0: return err(sockets.invalidCode(), "invalid timeout")
|   |   unsafe
|   |   |   return self.connectBy(host, port, kind, netos.ms_connect_deadline(milliseconds), stop.flag)
|
|   [result<void>]connectBy(string: host, i32: port, i32: kind, i64: deadline, ptr<void>: cancel) @private
|   |   self.prepare()?
|   |   result<array<NetAddress>> looked = sockets.lookup(host, port, kind, false, deadline, cancel)
|   |   if !looked.ok
|   |   |   sockets.cleanup()
|   |   |   return err(looked.code, looked.error)
|   |   array<NetAddress> found = looked.value
|   |   i32 left = len(found)
|   |   // A name can have several addresses: try them in order, keep the last failure
|   |   i32 code = 0
|   |   string failure = ""
|   |   for address in found
|   |   |   result<void> opened = self.connectTo(address, kind, deadline, left, cancel)
|   |   |   left -= 1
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
|   |   self.prepare()?
|   |   result<array<NetAddress>> looked = sockets.resolveAll(host, port, kind, true)
|   |   if !looked.ok
|   |   |   sockets.cleanup()
|   |   |   return err(looked.code, looked.error)
|   |   array<NetAddress> found = looked.value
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
|   [result<void>]prepare() @private
|   |   if self.isOpen(): return err(sockets.invalidCode(), "socket already open")
|   |   return sockets.startup()
|
|   // One attempt without WSAStartup bookkeeping; on failure the descriptor is closed again
|   [result<void>]connectTo(NetAddress: address, i32: kind, i64: deadline, i32: left, ptr<void>: cancel) @private
|   |   NetAddress target = address
|   |   comptime if target.os == "linux"
|   |   |   u32 size = 16
|   |   comptime if target.os == "windows"
|   |   |   i32 size = 16
|   |   if sockets.isIPv6(address): size = 28
|   |   unsafe
|   |   |   fd ^= netos.socket(address.family->i32, kind, 0)
|   |   |   if fd == -1: return err(sockets.lastError(), "socket failed")
|   |   |   i1 limited = deadline != 0 or !ptrNull(cancel)
|   |   |   if limited and netos.ms_socket_blocking(fd->i64, 0) != 0: return self.failed(fd->i64, "connect failed")
|   |   |   if netos.connect(fd, addr(target), size) != 0
|   |   |   |   if !limited or !sockets.connecting(sockets.lastError()): return self.failed(fd->i64, "connect failed")
|   |   |   |   i32 code = netos.ms_connect_wait(fd->i64, deadline, left, cancel)
|   |   |   |   if code != 0
|   |   |   |   |   self.closeRaw(fd->i64)
|   |   |   |   |   return err(code, sockets.message(code, "connect failed"))
|   |   |   if limited and netos.ms_socket_blocking(fd->i64, 1) != 0: return self.failed(fd->i64, "connect failed")
|   |   |   self.handle = netos.ms_handle_new(fd->i64)
|   |   self.wide = sockets.isIPv6(address)
|   |   return ok()
|
|   [result<void>]bindTo(NetAddress: address, i32: kind) @private
|   |   NetAddress target = address
|   |   i1 wide = sockets.isIPv6(address)
|   |   comptime if target.os == "linux"
|   |   |   u32 size = 16
|   |   comptime if target.os == "windows"
|   |   |   i32 size = 16
|   |   if wide: size = 28
|   |   unsafe
|   |   |   fd ^= netos.socket(address.family->i32, kind, 0)
|   |   |   if fd == -1: return err(sockets.lastError(), "socket failed")
|   |   |   i32 status = 0
|   |   |   if wide
|   |   |   |   // IPV6_V6ONLY off: the default depends on the system, and :: must serve IPv4 everywhere
|   |   |   |   i32 only = 0
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   status = netos.setsockopt(fd, 41, 26, addr(only), 4)
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   status = netos.setsockopt(fd, 41, 27, addr(only), 4)
|   |   |   // Linux keeps a closed port in TIME_WAIT; without SO_REUSEADDR a restarted server cannot bind.
|   |   |   // On Windows the same option lets another process steal the port, so it is not set there.
|   |   |   comptime if target.os == "linux"
|   |   |   |   i32 enable = 1
|   |   |   |   if status == 0: status = netos.setsockopt(fd, 1, 2, addr(enable), 4)
|   |   |   if status == 0: status = netos.bind(fd, addr(target), size)
|   |   |   if status == 0 and kind == 1: status = netos.listen(fd, 128)
|   |   |   if status != 0: return self.failed(fd->i64, "bind or listen failed")
|   |   |   self.handle = netos.ms_handle_new(fd->i64)
|   |   self.wide = wide
|   |   return ok()
|
|   // Reads the error code first: closing the descriptor could replace it
|   [result<void>]failed(i64: fd, string: failure) @private
|   |   i32 code = sockets.lastError()
|   |   self.closeRaw(fd)
|   |   return err(code, failure)
|
|   // Waits for the next client. The listening socket goes on listening
|   [result<NetSocket>]accept()
|   |   fd ^= self.enter()
|   |   if fd == -1: return err(sockets.closedCode(), "socket closed")
|   |   NetSocket client = NetSocket()
|   |   NetAddress peer = NetAddress()
|   |   result<void> started = sockets.startup()
|   |   i32 code = started.code
|   |   string failure = started.error
|   |   while started.ok
|   |   |   unsafe
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   u32 size = 28
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   i32 size = 28
|   |   |   |   opened ^= netos.accept(fd, addr(peer), addr(size))
|   |   |   |   if opened != -1
|   |   |   |   |   client.handle = netos.ms_handle_new(opened->i64)
|   |   |   |   |   sockets.unmap(peer)
|   |   |   |   |   client.remote = peer
|   |   |   |   |   self.leave()
|   |   |   |   |   return ok(client)
|   |   |   code = sockets.lastError()
|   |   |   if !sockets.interrupted(code)
|   |   |   |   sockets.cleanup()
|   |   |   |   failure = sockets.message(code, "accept failed")
|   |   |   |   break
|   |   if !self.leave(): return err(sockets.closedCode(), "socket closed")
|   |   return err(code, failure)
|
|   // Number of bytes read; 0 means the peer closed the connection
|   [result<i32>]read(array<u8>: buffer)
|   |   fd ^= self.enter()
|   |   if fd == -1: return err(sockets.closedCode(), "socket closed")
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
|   |   if !self.leave() and n <= 0: return err(sockets.closedCode(), "socket closed")
|   |   if n < 0: return err(code, sockets.message(code, "recv failed"))
|   |   return ok(n->i32)
|
|   // Sends all bytes. After an error a part of them may already be sent
|   [result<void>]write(array<u8>: buffer)
|   |   fd ^= self.enter()
|   |   if fd == -1: return err(sockets.closedCode(), "socket closed")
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
|   |   if !self.leave() and sent != len(buffer): return err(sockets.closedCode(), "socket closed")
|   |   if len(failure) > 0: return err(code, failure)
|   |   // The count comes from the system, so it is checked before the write is called complete
|   |   if sent != len(buffer): return err("send reported a wrong size")
|   |   return ok()
|
|   // One datagram
|   [result<void>]sendTo(NetAddress: peer, array<u8>: buffer)
|   |   fd ^= self.enter()
|   |   if fd == -1: return err(sockets.closedCode(), "socket closed")
|   |   NetAddress target = peer
|   |   if self.wide: target = sockets.mapped(peer)
|   |   comptime if target.os == "linux"
|   |   |   u32 size = 16
|   |   comptime if target.os == "windows"
|   |   |   i32 size = 16
|   |   if sockets.isIPv6(target): size = 28
|   |   i64 n = 0
|   |   i32 code = 0
|   |   while true
|   |   |   unsafe
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   n = netos.sendto(fd, data(buffer), len(buffer)->usize, 0, addr(target), size)->i64
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   n = netos.sendto(fd, data(buffer), len(buffer), 0, addr(target), size)->i64
|   |   |   if n >= 0: break
|   |   |   code = sockets.lastError()
|   |   |   if !sockets.interrupted(code): break
|   |   if !self.leave() and n < 0: return err(sockets.closedCode(), "socket closed")
|   |   if n < 0: return err(code, sockets.message(code, "sendto failed"))
|   |   if n != len(buffer): return err("incomplete datagram")
|   |   return ok()
|
|   // One datagram; writes its sender to peer and returns the size
|   [result<i32>]receiveFrom(array<u8>: buffer, NetAddress: peer)
|   |   fd ^= self.enter()
|   |   if fd == -1: return err(sockets.closedCode(), "socket closed")
|   |   i64 n = 0
|   |   i32 code = 0
|   |   while true
|   |   |   unsafe
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   u32 size = 28
|   |   |   |   |   n = netos.recvfrom(fd, data(buffer), len(buffer)->usize, 0, addr(peer), addr(size))->i64
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   i32 size = 28
|   |   |   |   |   n = netos.recvfrom(fd, data(buffer), len(buffer), 0, addr(peer), addr(size))->i64
|   |   |   if n >= 0: break
|   |   |   code = sockets.lastError()
|   |   |   if !sockets.interrupted(code): break
|   |   if !self.leave() and n <= 0: return err(sockets.closedCode(), "socket closed")
|   |   if n < 0: return err(code, sockets.message(code, "recvfrom failed"))
|   |   if n > len(buffer): return err("recvfrom reported a wrong size")
|   |   sockets.unmap(peer)
|   |   return ok(n->i32)
|
|   // Limits how long one read or write waits; 0 waits forever. An expired wait is an error "timed out".
|   [result<void>]setTimeout(i32: milliseconds)
|   |   if milliseconds < 0: return err(sockets.invalidCode(), "invalid timeout")
|   |   fd ^= self.enter()
|   |   if fd == -1: return err(sockets.closedCode(), "socket closed")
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
|   // true: small writes leave at once instead of waiting for the previous ones to be confirmed (TCP_NODELAY)
|   [result<void>]setNoDelay(i1: enabled)
|   |   fd ^= self.enter()
|   |   if fd == -1: return err(sockets.closedCode(), "socket closed")
|   |   i32 value = 0
|   |   if enabled: value = 1
|   |   i32 status = 0
|   |   unsafe
|   |   |   status = netos.setsockopt(fd, 6, 1, addr(value), 4)
|   |   return self.finished(status, "setsockopt failed")
|
|   // The shared state for native functions of mono.net and sockets.shared
|   [ptr<void>]raw()
|   |   return self.handle
|
|   // Tells the peer no more data will come; reading still works
|   [result<void>]shutdownWrite()
|   |   fd ^= self.enter()
|   |   if fd == -1: return err(sockets.closedCode(), "socket closed")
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
|   // The port on this side. After listening on port 0 this is the port the system picked
|   [result<i32>]localPort()
|   |   fd ^= self.enter()
|   |   if fd == -1: return err(sockets.closedCode(), "socket closed")
|   |   NetAddress address = NetAddress()
|   |   comptime if target.os == "linux"
|   |   |   u32 size = 28
|   |   comptime if target.os == "windows"
|   |   |   i32 size = 28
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
