use mono.net.socket

// How many bytes after start end on a whole UTF-8 character. Invalid bytes are left for the decoder to report.
[i32]ms_tcp_utf8_cut(array<u8>: bytes, i32: start) @private @pure
|   i32 n = len(bytes)
|   i32 i = n - 1
|   while i >= start and i >= 0 and i < n and i >= n - 4
|   |   i32 b = bytes[i]->i32
|   |   if b < 128 or b >= 192
|   |   |   i32 need = 1
|   |   |   if b >= 240: need = 4
|   |   |   else if b >= 224: need = 3
|   |   |   else if b >= 192: need = 2
|   |   |   if i + need > n: return i - start
|   |   |   return n - start
|   |   i -= 1
|   return n - start

// Where the delimiter starts, counted from start. The search begins at start + from. If the delimiter is not there,
// the first place where it could still start once more bytes arrive.
[i32]ms_tcp_find(array<u8>: bytes, i32: start, i32: from, array<u8>: delimiter) @private @pure
|   i32 i = start + from
|   i32 last = len(bytes) - len(delimiter)
|   while i >= 0 and i <= last
|   |   i32 same = 0
|   |   while same >= 0 and same < len(delimiter) and i + same < len(bytes) and bytes[i + same] == delimiter[same]
|   |   |   same += 1
|   |   if same == len(delimiter): return i - start
|   |   i += 1
|   return i - start

// A TCP connection. Reads share one buffer, so readLine, readExact and read can be mixed
[struct]TcpStream
|   NetSocket socket = NetSocket()
|   // Bytes that arrived but were not returned yet: pending[position:]. Every read starts with them
|   array<u8> pending = [] @private
|   i32 position = 0 @private
|
|   [i32]available() @private @pure
|   |   return len(self.pending) - self.position
|
|   // Waits for more data and adds it to pending. 0 means the peer closed the connection
|   [result<i32>]fill() @private
|   |   array<u8> chunk = make<u8>(8192)
|   |   i32 n = self.socket.read(chunk)?
|   |   if n > 0 and n <= len(chunk)
|   |   |   if self.position > 0
|   |   |   |   self.pending = ms_bytes_slice(self.pending, self.position, len(self.pending))
|   |   |   |   self.position = 0
|   |   |   resize(chunk, n)
|   |   |   ms_bytes_append(self.pending, chunk)
|   |   return ok(n)
|
|   // The next count bytes, which must be available. skip more are dropped after them
|   [array<u8>]take(i32: count, i32: skip) @private
|   |   array<u8> bytes = ms_bytes_slice(self.pending, self.position, self.position + count)
|   |   self.position += count + skip
|   |   if self.position >= len(self.pending)
|   |   |   self.pending = []
|   |   |   self.position = 0
|   |   return bytes
|
|   // Number of bytes read; 0 means the peer closed the connection
|   [result<i32>]read(array<u8>: buffer)
|   |   i32 n = self.available()
|   |   if n == 0: return self.socket.read(buffer)
|   |   if n > len(buffer): n = len(buffer)
|   |   array<u8> bytes = self.take(n, 0)
|   |   // Always true, the check is for the verifier
|   |   if len(bytes) <= len(buffer): copyInto(buffer, 0, bytes)
|   |   return ok(n)
|
|   // Exactly count bytes. After an error, a timeout included, the bytes that did arrive stay for the next read
|   [result<array<u8>>]readExact(i32: count)
|   |   if count < 0: return err(sockets.invalidCode(), "invalid byte count")
|   |   while self.available() < count
|   |   |   if self.fill()? == 0: return err(sockets.endedCode(), "connection closed")
|   |   return ok(self.take(count, 0))
|
|   // Bytes before delimiter. The delimiter itself is dropped. More than limit bytes without it is an error.
|   // After an error the bytes stay for the next read
|   [result<array<u8>>]readUntil(array<u8>: delimiter, i32: limit)
|   |   if len(delimiter) == 0: return err(sockets.invalidCode(), "empty delimiter")
|   |   if limit < 0: return err(sockets.invalidCode(), "invalid limit")
|   |   i32 checked = 0          // the delimiter does not start in these bytes
|   |   while true
|   |   |   checked = ms_tcp_find(self.pending, self.position, checked, delimiter)
|   |   |   if checked > limit: return err("delimiter not found within limit")
|   |   |   if checked + len(delimiter) <= self.available(): return ok(self.take(checked, len(delimiter)))
|   |   |   if self.fill()? == 0: return err(sockets.endedCode(), "connection closed")
|   |   return err("unreachable")
|
|   // Bytes before a text delimiter. The delimiter itself is dropped. More than limit bytes without it is an error
|   [result<array<u8>>]readUntil(string: delimiter, i32: limit)
|   |   return self.readUntil(ms_bytes_from_string(delimiter), limit)
|
|   // One line without its "\n" or "\r\n", at most limit bytes long
|   [result<string>]readLine(i32: limit)
|   |   array<u8> line = self.readUntil("\n", limit)?
|   |   i32 n = len(line)
|   |   if n > 0 and line[n - 1] == 13: resize(line, n - 1)
|   |   return ms_bytes_to_string(line)
|
|   // One line without its "\n" or "\r\n", at most 65536 bytes long
|   [result<string>]readLine()
|   |   return self.readLine(65536)
|
|   // Waits until there is something to read or the peer closes the connection. true: nothing more will come
|   [result<i1>]atEnd()
|   |   if self.available() > 0: return ok(false)
|   |   return ok(self.fill()? == 0)
|
|   // Sends all bytes. After an error a part of them may already be sent
|   [result<void>]write(array<u8>: buffer)
|   |   return self.socket.write(buffer)
|
|   // Sends all bytes of the text
|   [result<void>]write(string: text)
|   |   return self.write(ms_bytes_from_string(text))
|
|   // Text that has arrived so far, at least one character. "" means the peer closed the connection.
|   // A UTF-8 character split between two packets is kept until the rest arrives.
|   [result<string>]readText()
|   |   while true
|   |   |   i32 cut = ms_tcp_utf8_cut(self.pending, self.position)
|   |   |   if cut > 0: return ms_bytes_to_string(self.take(cut, 0))
|   |   |   if self.fill()? == 0
|   |   |   |   if self.available() == 0: return ok("")
|   |   |   |   self.take(self.available(), 0)
|   |   |   |   return err(sockets.endedCode(), "connection closed inside a UTF-8 character")
|   |   return err("unreachable")
|
|   // Address of the other end
|   [NetAddress]peer()
|   |   return self.socket.remote
|
|   // Limits how long each read and write waits, in milliseconds; 0 waits forever
|   [result<void>]setTimeout(i32: milliseconds)
|   |   return self.socket.setTimeout(milliseconds)
|
|   // Sends end of stream to the peer; this side can still read the reply
|   [result<void>]shutdownWrite()
|   |   return self.socket.shutdownWrite()
|
|   // Closes the connection for all copies of this stream
|   [result<void>]close()
|   |   return self.socket.close()

// A port that accepts TCP connections, from tcp.listen
[struct]TcpListener
|   NetSocket socket = NetSocket()
|
|   // Waits for the next client
|   [result<TcpStream>]accept()
|   |   TcpStream client = TcpStream()
|   |   client.socket = self.socket.accept()?
|   |   return ok(client)
|
|   // The port it listens on. Useful after tcp.listen with port 0
|   [result<i32>]localPort()
|   |   return self.socket.localPort()
|
|   // Limits how long accept waits; 0 waits forever
|   [result<void>]setTimeout(i32: milliseconds)
|   |   return self.socket.setTimeout(milliseconds)
|
|   // Stops listening. Connections that were already accepted stay open
|   [result<void>]close()
|   |   return self.socket.close()

// TCP client and server. The code of an error goes to sockets.reason
[namespace]tcp
|   // Connects to host, a name or an address. The limit of waiting is left to the system
|   [result<TcpStream>]connect(string: host, i32: port)
|   |   TcpStream stream = TcpStream()
|   |   stream.socket.connect(host, port, 1)?
|   |   return ok(stream)
|
|   // Gives up after so many milliseconds, DNS lookup included. 0 leaves the limit to the system.
|   // It does not limit later reads and writes, see setTimeout
|   [result<TcpStream>]connect(string: host, i32: port, i32: milliseconds)
|   |   TcpStream stream = TcpStream()
|   |   stream.socket.connect(host, port, 1, milliseconds)?
|   |   return ok(stream)
|
|   // The same, but stop.cancel() in another task ends the attempt with the error "canceled"
|   [result<TcpStream>]connect(string: host, i32: port, i32: milliseconds, NetCancel: stop)
|   |   TcpStream stream = TcpStream()
|   |   stream.socket.connect(host, port, 1, milliseconds, stop)?
|   |   return ok(stream)
|
|   // host "" listens on all IPv4 interfaces, "::" on all IPv4 and IPv6 ones, port 0 picks a free port
|   [result<TcpListener>]listen(string: host, i32: port)
|   |   TcpListener server = TcpListener()
|   |   server.socket.bind(host, port, 1)?
|   |   return ok(server)
