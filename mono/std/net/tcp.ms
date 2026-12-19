use mono.net.socket

// Length of the prefix that ends on a whole UTF-8 character. Invalid bytes are left for the decoder to report.
[i32]ms_tcp_utf8_cut(array<u8>: bytes) @private @pure
|   i32 n = len(bytes)
|   i32 i = n - 1
|   while i >= 0 and i >= n - 4
|   |   i32 b = bytes[i]->i32
|   |   if b < 128 or b >= 192
|   |   |   i32 need = 1
|   |   |   if b >= 240: need = 4
|   |   |   else if b >= 224: need = 3
|   |   |   else if b >= 192: need = 2
|   |   |   if i + need > n: return i
|   |   |   return n
|   |   i -= 1
|   return n

[struct]TcpStream
|   NetSocket socket = NetSocket()
|   // Start of a UTF-8 character that readText got only partly
|   array<u8> pending = []
|
|   // Number of bytes read; 0 means the peer closed the connection
|   [result<i32>]read(array<u8>: buffer)
|   |   if self.socket.fd == -1: return err("socket closed")
|   |   if len(buffer) == 0: return ok(0)
|   |   while true
|   |   |   unsafe
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   isize n = netos.recv(self.socket.fd, data(buffer), len(buffer)->usize, 0)
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   i32 n = netos.recv(self.socket.fd, data(buffer), len(buffer), 0)
|   |   |   |   if n >= 0: return ok(n->i32)
|   |   |   i32 code = sockets.lastError()
|   |   |   if !sockets.interrupted(code): return err(code, sockets.message(code, "recv failed"))
|   |   return err("unreachable")
|
|   [result<void>]write(array<u8>: buffer)
|   |   if self.socket.fd == -1: return err("socket closed")
|   |   i32 sent = 0
|   |   while sent < len(buffer)
|   |   |   unsafe
|   |   |   |   ptr<u8> start = ptrAdd(data(buffer), sent)
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   // MSG_NOSIGNAL: a closed peer gives EPIPE instead of killing the process with SIGPIPE
|   |   |   |   |   isize n = netos.send(self.socket.fd, start, (len(buffer) - sent)->usize, 16384)
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   i32 n = netos.send(self.socket.fd, start, len(buffer) - sent, 0)
|   |   |   |   if n > 0: sent += n->i32
|   |   |   |   else if n == 0: return err("send made no progress")
|   |   |   |   else
|   |   |   |   |   i32 code = sockets.lastError()
|   |   |   |   |   if !sockets.interrupted(code): return err(code, sockets.message(code, "send failed"))
|   |   return ok()
|
|   [result<void>]write(string: text)
|   |   return self.write(ms_bytes_from_string(text))
|
|   // Text that has arrived so far, at least one character. "" means the peer closed the connection.
|   // A UTF-8 character split between two packets is kept until the rest arrives.
|   [result<string>]readText()
|   |   array<u8> buffer = make<u8>(4096)
|   |   while true
|   |   |   i32 n = self.read(buffer)?
|   |   |   if n == 0
|   |   |   |   if len(self.pending) == 0: return ok("")
|   |   |   |   self.pending = []
|   |   |   |   return err("connection closed inside a UTF-8 character")
|   |   |   array<u8> bytes = self.pending
|   |   |   ms_bytes_append(bytes, ms_bytes_slice(buffer, 0, n))
|   |   |   i32 cut = ms_tcp_utf8_cut(bytes)
|   |   |   if cut > 0
|   |   |   |   self.pending = ms_bytes_slice(bytes, cut, len(bytes))
|   |   |   |   return ms_bytes_to_string(ms_bytes_slice(bytes, 0, cut))
|   |   |   self.pending = bytes
|   |   return err("unreachable")
|
|   // Address of the other end
|   [NetAddress]peer()
|   |   return self.socket.remote
|
|   [result<void>]setTimeout(i32: milliseconds)
|   |   return self.socket.setTimeout(milliseconds)
|
|   // Sends end of stream to the peer; this side can still read the reply
|   [result<void>]shutdownWrite()
|   |   return self.socket.shutdownWrite()
|
|   [result<void>]close()
|   |   return self.socket.close()

[struct]TcpListener
|   NetSocket socket = NetSocket()
|
|   [result<TcpStream>]accept()
|   |   if self.socket.fd == -1: return err("socket closed")
|   |   TcpStream client = TcpStream()
|   |   NetAddress peer = NetAddress()
|   |   sockets.startup()?
|   |   while true
|   |   |   unsafe
|   |   |   |   comptime if target.os == "linux"
|   |   |   |   |   u32 size = 16
|   |   |   |   comptime if target.os == "windows"
|   |   |   |   |   i32 size = 16
|   |   |   |   client.socket.fd = netos.accept(self.socket.fd, addr(peer), addr(size))
|   |   |   if client.socket.fd != -1
|   |   |   |   client.socket.remote = peer
|   |   |   |   return ok(client)
|   |   |   i32 code = sockets.lastError()
|   |   |   if !sockets.interrupted(code)
|   |   |   |   sockets.cleanup()
|   |   |   |   return err(code, sockets.message(code, "accept failed"))
|   |   return err("unreachable")
|
|   [result<i32>]localPort()
|   |   return self.socket.localPort()
|
|   // Limits how long accept waits; 0 waits forever
|   [result<void>]setTimeout(i32: milliseconds)
|   |   return self.socket.setTimeout(milliseconds)
|
|   [result<void>]close()
|   |   return self.socket.close()

[namespace]tcp
|   [result<TcpStream>]connect(string: host, i32: port)
|   |   TcpStream stream = TcpStream()
|   |   stream.socket.open(host, port, 1, false)?
|   |   return ok(stream)
|
|   // host "" listens on all interfaces, port 0 picks a free port
|   [result<TcpListener>]listen(string: host, i32: port)
|   |   TcpListener server = TcpListener()
|   |   server.socket.open(host, port, 1, true)?
|   |   return ok(server)
