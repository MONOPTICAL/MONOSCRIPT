// HTTP/1.1 server. llhttp parses the requests, everything else is here. One task serves one connection at a time,
// so Server.workers is the limit of parallel requests. TLS is left to a proxy in front of the server
use mono.net.socket, mono.net.url, mono.core.strings, mono.core.time, mono.log

// HTTP/1.1 server without TLS: listen, then serve with one handler for all requests
[namespace]httpserver
|   // One client. Request and Response of the same exchange share it
|   [struct]Link
|   |   NetSocket socket = NetSocket()
|   |   ptr<void> parser = null
|   |   array<u8> input = []         // input[start:end] has arrived but is not parsed yet
|   |   i32 start = 0
|   |   i32 end = 0
|   |   i32 timeout = 0              // for the current phase, counted from since. 0: no limit
|   |   time.Instant since = time.monotonic()
|   |   i32 writeTimeout = 0
|   |   i32 failure = 0              // the status that explains a broken request
|   |   i1 done = false              // the request has been read to its end
|   |   i1 waiting = false           // the client sends the body only after "100 Continue"
|   |   i1 gone = false              // the connection broke
|   |   string allowed = ""           // methods of the routes that fit only by the path
|   |
|   |   // Starts a new time limit, 0 for none
|   |   [void]limit(i32: milliseconds)
|   |   |   self.timeout = milliseconds
|   |   |   self.since = time.monotonic()
|   |
|   |   // Waits for the next bytes when all the previous ones are parsed
|   |   [result<void>]fill()
|   |   |   i64 left = 0
|   |   |   if self.timeout > 0
|   |   |   |   left = self.timeout->i64 - self.since.elapsed().millis()
|   |   |   |   if left <= 0: return self.expired()
|   |   |   self.socket.setTimeout(left->i32)?
|   |   |   result<i32> got = self.socket.read(self.input)
|   |   |   if !got.ok
|   |   |   |   if sockets.timedOut(got.code): return self.expired()
|   |   |   |   self.gone = true
|   |   |   |   return err(got.code, got.error)
|   |   |   if got.value == 0
|   |   |   |   self.gone = true
|   |   |   |   return err(sockets.endedCode(), "connection closed")
|   |   |   self.start = 0
|   |   |   self.end = got.value
|   |   |   return ok()
|   |
|   |   // The error of a client that was too slow
|   |   [result<void>]expired()
|   |   |   self.failure = 408
|   |   |   return err(408, "request timed out")
|   |
|   |   // Gives the bytes that have arrived to the parser
|   |   [result<void>]feed()
|   |   |   result<i32> taken = ms_httpd_feed(self.parser, self.input, self.start, self.end)
|   |   |   if !taken.ok
|   |   |   |   self.failure = taken.code
|   |   |   |   return err(taken.code, taken.error)
|   |   |   self.start += taken.value
|   |   |   if ms_httpd_state(self.parser) == 2: self.done = true
|   |   |   return ok()
|   |
|   |   // The next part of the body, empty at its end
|   |   [result<array<u8>>]part()
|   |   |   array<u8> bytes = []
|   |   |   while !self.done
|   |   |   |   if self.failure != 0: return err(self.failure, "request is broken")
|   |   |   |   if self.waiting
|   |   |   |   |   self.waiting = false
|   |   |   |   |   self.send(ms_bytes_from_string("HTTP/1.1 100 Continue\r\n\r\n"))?
|   |   |   |   if self.start == self.end: self.fill()?
|   |   |   |   self.feed()?
|   |   |   |   ms_httpd_take(self.parser, bytes)
|   |   |   |   if len(bytes) > 0: return ok(bytes)
|   |   |   return ok(bytes)
|   |
|   |   // Parses the bytes of an ignored body that are already here, so that a small one does not cost the connection
|   |   [void]skim()
|   |   |   array<u8> dropped = []
|   |   |   while !self.done and self.failure == 0 and !self.waiting and self.start < self.end
|   |   |   |   _ ^= self.feed()
|   |   |   |   ms_httpd_take(self.parser, dropped)
|   |
|   |   // Closing a socket with unread bytes makes the system drop the answer on its way to the client.
|   |   // Tells the client that nothing more will come and gives it a moment to stop
|   |   [void]linger()
|   |   |   if self.gone or (self.done and self.start == self.end): return
|   |   |   result<void> told = self.socket.shutdownWrite()
|   |   |   if !told.ok: return
|   |   |   self.limit(1000)
|   |   |   while true
|   |   |   |   result<void> more = self.fill()
|   |   |   |   if !more.ok: return
|   |
|   |   // Sends bytes to the client within writeTimeout
|   |   [result<void>]send(array<u8>: bytes)
|   |   |   self.socket.setTimeout(self.writeTimeout)?
|   |   |   result<void> sent = self.socket.write(bytes)
|   |   |   if !sent.ok: self.gone = true
|   |   |   return sent
|
|   // A request of a client. The body is not read yet: use read, readAll or text
|   [struct]Request
|   |   string method = ""
|   |   string target = ""              // as the client sent it
|   |   string path = ""                // without the query, still encoded
|   |   string queryText = ""
|   |   array<string> headers = []      // "Name: value"
|   |   NetAddress remote = NetAddress()
|   |   map<string, string> values = {} @private
|   |   array<string> parts = [] @private // decoded segments of path
|   |   Link link = Link() @private
|   |   array<u8> pending = [] @private
|   |   i32 position = 0 @private
|   |
|   |   // Whether the request fits. {name} is one segment, {name...} at the end is the whole rest of the path,
|   |   // param returns what they matched. The pattern means the same without its first slash.
|   |   // A GET route fits HEAD too: the server drops the body itself
|   |   [i1]route(string: method, string: pattern)
|   |   |   string path = pattern
|   |   |   if len(path) > 0 and path[0] == '/': path = strings.substr(path, 1, len(path) - 1)
|   |   |   map<string, string> found = {}
|   |   |   array<string> wanted = strings.split(path, "/")
|   |   |   if !httpserver.fits(wanted, self.parts, found): return false
|   |   |   if method == self.method or (method == "GET" and self.method == "HEAD")
|   |   |   |   self.values = found
|   |   |   |   return true
|   |   |   if len(self.link.allowed) > 0: self.link.allowed += ", "
|   |   |   self.link.allowed += method
|   |   |   if method == "GET": self.link.allowed += ", HEAD"
|   |   |   return false
|   |
|   |   // The first field with this name in any letter case
|   |   [result<string>]header(string: name)
|   |   |   array<string> found = self.all(name)
|   |   |   if len(found) == 0: return err("no header " + name)
|   |   |   return ok(found[0])
|   |
|   |   // All values of the header with this name in any letter case
|   |   [array<string>]all(string: name)
|   |   |   return httpserver.fields(self.headers, name)
|   |
|   |   // The decoded part of the path that matched {name} in the last route, "" if there is no such name
|   |   [string]param(string: name)
|   |   |   if has(self.values, name): return self.values[name]
|   |   |   return ""
|   |
|   |   // A handler that returns an error of query, read, readAll or text answers with the status of a client's mistake
|   |   [result<url.Query>]query()
|   |   |   result<url.Query> parsed = url.parseQuery(self.queryText)
|   |   |   if !parsed.ok: self.link.failure = 400
|   |   |   return parsed
|   |
|   |   // Number of body bytes put into the buffer, 0 at the end
|   |   [result<i32>]read(array<u8>: buffer)
|   |   |   if self.position < 0 or self.position >= len(self.pending)
|   |   |   |   self.pending = self.link.part()?
|   |   |   |   self.position = 0
|   |   |   array<u8> ready = self.pending
|   |   |   i32 from = self.position
|   |   |   if from < 0 or from >= len(ready): return ok(0)
|   |   |   i32 n = len(ready) - from
|   |   |   if n > len(buffer): n = len(buffer)
|   |   |   copyInto(buffer, 0, ready, from, n)
|   |   |   self.position = from + n
|   |   |   return ok(n)
|   |
|   |   // The rest of the body
|   |   [result<array<u8>>]readAll()
|   |   |   array<u8> body = ms_bytes_slice(self.pending, self.position, len(self.pending))
|   |   |   self.pending = []
|   |   |   self.position = 0
|   |   |   while true
|   |   |   |   array<u8> part = self.link.part()?
|   |   |   |   if len(part) == 0: return ok(body)
|   |   |   |   ms_bytes_append(body, part)
|   |   |   return err("unreachable")
|   |
|   |   // The rest of the body as text. Broken UTF-8 and a zero byte are errors, and the client gets 400
|   |   [result<string>]text()
|   |   |   array<u8> body = self.readAll()?
|   |   |   result<string> decoded = ms_bytes_to_string(body)
|   |   |   if !decoded.ok
|   |   |   |   self.link.failure = 400
|   |   |   |   return err(400, "body is not UTF-8 text")
|   |   |   return decoded
|
|   // send answers with a complete body, write sends a body in parts. A handler that does neither answers with an empty body
|   [struct]Response
|   |   i32 status = 200
|   |   array<string> headers = [] @private
|   |   Link link = Link() @private
|   |   i1 started = false @private
|   |   i1 keep = false @private        // the connection stays open for the next request
|   |   i1 silent = false @private      // HEAD: headers only
|   |   i1 old = false @private         // HTTP/1.0: no chunks
|   |   i1 chunked = false @private
|   |   string wrong = "" @private
|   |
|   |   // Adds a field, a name can repeat. The server itself sets Content-Length, Transfer-Encoding, Connection and Date
|   |   [void]header(string: name, string: value)
|   |   |   string low = strings.lower(name)
|   |   |   if !httpserver.isToken(name) or !httpserver.isValue(value): self.wrong = "invalid response header"
|   |   |   else if low == "content-length" or low == "transfer-encoding" or low == "connection" or low == "date"
|   |   |   |   self.wrong = "response header " + name + " is set by the server"
|   |   |   else if len(self.headers) < 2147483647: push(self.headers, name + ": " + value)  // always true, for the verifier
|   |
|   |   // Answers with a complete body. A second answer to the same request is an error
|   |   [result<void>]send(array<u8>: body)
|   |   |   if self.started: return err("response already started")
|   |   |   self.link.skim()
|   |   |   if !self.link.done: self.keep = false
|   |   |   array<u8> bytes = self.head(len(body)->i64)?
|   |   |   if !self.empty(): ms_bytes_append(bytes, body)
|   |   |   return self.link.send(bytes)
|   |
|   |   // Answers with text. Content-Type is text/plain unless it was set
|   |   [result<void>]send(string: text)
|   |   |   self.kind("text/plain; charset=utf-8")
|   |   |   return self.send(ms_bytes_from_string(text))
|   |
|   |   // Answers with JSON text, for example from json.stringify. Content-Type is application/json unless it was set
|   |   [result<void>]json(string: text)
|   |   |   self.kind("application/json")
|   |   |   return self.send(ms_bytes_from_string(text))
|   |
|   |   // Sends these bytes at once. The first call sends the status and headers too. A slow client slows the writer down
|   |   [result<void>]write(array<u8>: part)
|   |   |   array<u8> bytes = []
|   |   |   if !self.started
|   |   |   |   if !self.link.done: self.keep = false
|   |   |   |   bytes = self.head(-1)?
|   |   |   if len(part) > 0 and !self.empty()
|   |   |   |   if self.chunked: ms_bytes_append(bytes, ms_bytes_from_string(httpserver.hex(len(part)) + "\r\n"))
|   |   |   |   ms_bytes_append(bytes, part)
|   |   |   |   if self.chunked: ms_bytes_append(bytes, ms_bytes_from_string("\r\n"))
|   |   |   if len(bytes) == 0: return ok()
|   |   |   return self.link.send(bytes)
|   |
|   |   // Sends the next part of the body as text
|   |   [result<void>]write(string: text)
|   |   |   return self.write(ms_bytes_from_string(text))
|   |
|   |   // For a request that fits no route: 404, or 405 if a route fits by the path but not by the method
|   |   [result<void>]notFound()
|   |   |   if len(self.link.allowed) == 0: return httpserver.refuseWith(self, 404)
|   |   |   self.header("Allow", self.link.allowed)
|   |   |   return httpserver.refuseWith(self, 405)
|   |
|   |   [i1]empty() @private
|   |   |   return self.silent or self.status == 204 or self.status == 304
|   |
|   |   [void]kind(string: type) @private
|   |   |   array<string> set = httpserver.fields(self.headers, "content-type")
|   |   |   if len(set) == 0: self.header("Content-Type", type)
|   |
|   |   // length -1: not known yet
|   |   [result<array<u8>>]head(i64: length) @private
|   |   |   if len(self.wrong) > 0: return err(self.wrong)
|   |   |   if self.status < 200 or self.status > 599: return err("invalid response status " + self.status)
|   |   |   self.started = true
|   |   |   string text = "HTTP/1.1 " + self.status + " " + httpserver.reason(self.status) + "\r\n"
|   |   |   string date = httpserver.date(time.now())
|   |   |   if len(date) > 0: text += "Date: " + date + "\r\n"
|   |   |   for line in self.headers
|   |   |   |   text += line + "\r\n"
|   |   |   if length >= 0
|   |   |   |   if self.status != 204 and self.status != 304: text += "Content-Length: " + length + "\r\n"
|   |   |   else if self.old: self.keep = false
|   |   |   else if self.status != 204 and self.status != 304
|   |   |   |   self.chunked = true
|   |   |   |   text += "Transfer-Encoding: chunked\r\n"
|   |   |   if !self.keep: text += "Connection: close\r\n"
|   |   |   else if self.old: text += "Connection: keep-alive\r\n"
|   |   |   return ok(ms_bytes_from_string(text + "\r\n"))
|   |
|   |   [result<void>]finish() @private
|   |   |   array<u8> nothing = []
|   |   |   if !self.started: return self.send(nothing)
|   |   |   if self.chunked and !self.silent: return self.link.send(ms_bytes_from_string("0\r\n\r\n"))
|   |   |   return ok()
|
|   // Times are in milliseconds, 0 means no limit. Copies share one listener and one shutdown
|   [struct]Server
|   |   i32 workers = 32              // requests and open connections at the same time, the others wait in line
|   |   i32 maxHeaders = 65536        // bytes of the request line and all headers, else 431
|   |   i64 maxBody = 8388608         // else 413. -1: no limit
|   |   i32 headerTimeout = 10000     // for the whole head, else 408
|   |   i32 bodyTimeout = 30000       // for the whole body, else 408
|   |   i32 writeTimeout = 30000      // while the client takes no bytes
|   |   i32 idleTimeout = 5000        // between two requests of one connection
|   |   log.Logger logger = log.create()
|   |   ptr<void> gate = null @private
|   |
|   |   // A server with the default limits. Change the fields before serve
|   |   [void]init()
|   |   |   self.gate = ms_gate_new()
|   |
|   |   // host "" listens on all IPv4 interfaces, "::" on all IPv4 and IPv6 ones, port 0 picks a free port.
|   |   // Returns the port. Clients can connect from now on, serve answers them
|   |   [result<i32>]listen(string: host, i32: port)
|   |   |   NetSocket socket = NetSocket()
|   |   |   socket.bind(host, port, 1)?
|   |   |   if ms_gate_listen(self.gate, socket.raw()) == 0
|   |   |   |   socket.close()?
|   |   |   |   return err("server is already listening or stopped")
|   |   |   return socket.localPort()
|   |
|   |   // Answers requests until shutdown in another task has finished. The handler runs in many tasks at once,
|   |   // and what it captures is copied for each of them: share data through channels.
|   |   // It is a parameter and not a field because a call through a field would have the unknown effect
|   |   [result<void>]serve(func<Request, Response, result<void>>: handler)
|   |   |   NetSocket listener = sockets.shared(ms_gate_listener(self.gate))
|   |   |   if !listener.isOpen(): return err("server is not listening")
|   |   |   if self.workers < 1 or self.headerTimeout < 0 or self.bodyTimeout < 0 or self.writeTimeout < 0 or self.idleTimeout < 0
|   |   |   |   return err("invalid server limits")
|   |   |   if ms_gate_start(self.gate, self.workers) == 0: return err("server is already running")
|   |   |   Server server = self
|   |   |   for i in range(self.workers)
|   |   |   |   _ ^= spawn([void]() -> httpserver.work(server, i, handler))
|   |   |   ms_gate_join(self.gate)
|   |   |   return ok()
|   |
|   |   // Stops accepting, closes idle connections and waits for the requests that are being answered.
|   |   // After so many milliseconds the rest is cut off, and the result is an error. 0 waits as long as it takes.
|   |   // Call it from another task, not from a handler: it would wait for itself
|   |   [result<void>]shutdown(i32: milliseconds)
|   |   |   if milliseconds < 0: return err("invalid timeout")
|   |   |   i64 deadline = sockets.deadline(milliseconds)
|   |   |   if ms_gate_stop(self.gate) == 0: return err("server is already stopped")
|   |   |   NetSocket listener = sockets.shared(ms_gate_listener(self.gate))
|   |   |   _ ^= listener.close()
|   |   |   self.cut(0)
|   |   |   i32 left = ms_gate_wait(self.gate, deadline)
|   |   |   if left > 0: self.cut(1)
|   |   |   ms_gate_finish(self.gate)
|   |   |   if left > 0: return err("interrupted " + left + " connections")
|   |   |   return ok()
|   |
|   |   [void]cut(i32: all) @private
|   |   |   array<i32> position = [0]
|   |   |   while true
|   |   |   |   NetSocket socket = sockets.shared(ms_gate_next(self.gate, position, all))
|   |   |   |   if len(position) == 0 or position[0] < 0: return
|   |   |   |   _ ^= socket.close()
|
|   // One of the tasks of a server: a client after a client
|   [void]work(Server: server, i32: slot, func<Request, Response, result<void>>: handler) @private
|   |   NetSocket listener = sockets.shared(ms_gate_listener(server.gate))
|   |   while ms_gate_stopping(server.gate) == 0
|   |   |   result<NetSocket> accepted = listener.accept()
|   |   |   if !accepted.ok
|   |   |   |   if sockets.reason(accepted.code) == sockets.Error.Closed: return
|   |   |   |   // The client has already left, or the process has too many open files
|   |   |   |   time.sleepMillis(20)
|   |   |   |   continue
|   |   |   NetSocket socket = accepted.value
|   |   |   if ms_gate_enter(server.gate, slot, socket.raw()) == 1
|   |   |   |   attempt
|   |   |   |   |   talk(server, socket, slot, handler)
|   |   |   |   panic info
|   |   |   |   |   server.logger.error("connection failed", {"error": info.message})
|   |   |   |   _ ^= socket.close()
|   |   |   |   ms_gate_leave(server.gate, slot)
|   |   |   else: _ ^= socket.close()
|
|   // All requests of one connection
|   [void]talk(Server: server, NetSocket: socket, i32: slot, func<Request, Response, result<void>>: handler) @private
|   |   _ ^= socket.setNoDelay(true)
|   |   Link link = Link()
|   |   link.socket = socket
|   |   link.parser = ms_httpd_parser(server.maxHeaders, server.maxBody)
|   |   link.input = make<u8>(16384)
|   |   link.writeTimeout = server.writeTimeout
|   |   i32 patience = server.headerTimeout
|   |   while true
|   |   |   // A client that leaves or stays silent between requests did nothing wrong
|   |   |   link.limit(patience)
|   |   |   patience = server.idleTimeout
|   |   |   if link.start == link.end
|   |   |   |   result<void> first = link.fill()
|   |   |   |   if !first.ok: return
|   |   |   i1 keep = ms_gate_busy(server.gate, slot, 1) == 1
|   |   |   link.limit(server.headerTimeout)
|   |   |   while link.failure == 0 and ms_httpd_state(link.parser) == 0
|   |   |   |   if link.start == link.end: _ ^= link.fill()
|   |   |   |   if link.gone: return
|   |   |   |   if link.failure == 0: _ ^= link.feed()
|   |   |   link.limit(server.bodyTimeout)
|   |   |   if !exchange(server, link, keep, handler)
|   |   |   |   link.linger()
|   |   |   |   return
|   |   |   if ms_gate_busy(server.gate, slot, 0) == 0 and link.start == link.end and ms_gate_stopping(server.gate) == 1: return
|   |   |   ms_httpd_reset(link.parser)
|   |   |   link.done = false
|   |   |   link.allowed = ""
|
|   // One request. true: the connection can take the next one
|   [i1]exchange(Server: server, Link: link, i1: keep, func<Request, Response, result<void>>: handler) @private
|   |   Request request = Request()
|   |   request.link = link
|   |   request.remote = link.socket.remote
|   |   Response response = Response()
|   |   response.link = link
|   |   if link.failure == 0
|   |   |   request.method = ms_httpd_method(link.parser)
|   |   |   request.target = ms_httpd_target(link.parser)
|   |   |   ms_httpd_headers(link.parser, request.headers)
|   |   |   link.done = ms_httpd_number(link.parser, 4) == 0
|   |   |   response.keep = keep and ms_httpd_number(link.parser, 3) == 1
|   |   |   response.silent = request.method == "HEAD"
|   |   |   response.old = ms_httpd_number(link.parser, 2) == 0
|   |   |   link.failure = check(request, response, link)
|   |   if link.failure != 0
|   |   |   refuse(response, link.failure)
|   |   |   return false
|   |   attempt
|   |   |   handler(request, response)?
|   |   |   response.finish()?
|   |   else error
|   |   |   failed(server, request, response, error.error)
|   |   panic info
|   |   |   failed(server, request, response, info.message + " at line " + info.line)
|   |   return response.keep and !link.gone and link.done and link.failure == 0
|
|   // 0 or the status that refuses the request
|   [i32]check(Request: request, Response: response, Link: link) @private
|   |   if ms_httpd_number(link.parser, 1) != 1: return 505
|   |   array<string> hosts = request.all("Host")
|   |   if len(hosts) > 1 or (len(hosts) == 0 and !response.old): return 400
|   |   if request.method == "CONNECT": return 501
|   |   array<string> expected = request.all("Expect")
|   |   if len(expected) > 0 and !response.old
|   |   |   if strings.lower(expected[0]) != "100-continue": return 417
|   |   |   link.waiting = !link.done
|   |   string target = request.target
|   |   if !strings.startsWith(target, "/") and target != "*"
|   |   |   // A proxy may send the whole address
|   |   |   result<url.Url> whole = url.parse(target)
|   |   |   if !whole.ok: return 400
|   |   |   url.Url address = whole.value
|   |   |   if address.scheme != "http" and address.scheme != "https": return 400
|   |   |   target = address.target()
|   |   i32 cut = strings.indexOf(target, "?")
|   |   request.path = target
|   |   if cut >= 0
|   |   |   request.path = strings.substr(target, 0, cut)
|   |   |   request.queryText = strings.substr(target, cut + 1, len(target) - cut - 1)
|   |   if !strings.startsWith(request.path, "/"): return 0
|   |   array<string> encoded = strings.split(strings.substr(request.path, 1, len(request.path) - 1), "/")
|   |   for part in encoded
|   |   |   result<string> decoded = url.decode(part)
|   |   |   // Dots are resolved by the client. Here they could only lead a handler out of its directory
|   |   |   if !decoded.ok or decoded.value == "." or decoded.value == "..": return 400
|   |   |   push(request.parts, decoded.value)
|   |   return 0
|
|   [i1]fits(array<string>: pattern, array<string>: parts, map<string, string>: values) @private
|   |   for i in range(len(pattern))
|   |   |   string piece = pattern[i]
|   |   |   if len(piece) >= 5 and strings.startsWith(piece, "{") and strings.endsWith(piece, "...}")
|   |   |   |   if i >= len(parts): return false
|   |   |   |   string rest = ""
|   |   |   |   for j in range(i, len(parts))
|   |   |   |   |   // An encoded slash would look like a border between segments here
|   |   |   |   |   if strings.indexOf(parts[j], "/") >= 0 or strings.indexOf(parts[j], "\\") >= 0: return false
|   |   |   |   |   if j > i: rest += "/"
|   |   |   |   |   rest += parts[j]
|   |   |   |   values[strings.substr(piece, 1, len(piece) - 5)] = rest
|   |   |   |   return true
|   |   |   if i >= len(parts): return false
|   |   |   if len(piece) >= 2 and strings.startsWith(piece, "{") and strings.endsWith(piece, "}")
|   |   |   |   if len(parts[i]) == 0: return false
|   |   |   |   values[strings.substr(piece, 1, len(piece) - 2)] = parts[i]
|   |   |   else if piece != parts[i]: return false
|   |   return len(pattern) == len(parts)
|
|   // The handler returned an error or panicked. The client learns only the status, the log gets the reason
|   [void]failed(Server: server, Request: request, Response: response, string: reason) @private
|   |   Link link = response.link
|   |   if link.gone or link.failure != 0
|   |   |   // Not the handler's fault: the client left, or its request turned out broken or too large
|   |   |   if !link.gone and !response.started: refuse(response, link.failure)
|   |   |   response.keep = false
|   |   |   return
|   |   server.logger.error("handler failed", {"method": request.method, "path": request.path, "error": reason})
|   |   if !response.started: refuse(response, 500)
|   |   // The end of the body is not sent, so the client sees that the answer is incomplete
|   |   response.keep = false
|
|   [void]refuse(Response: response, i32: status) @private
|   |   response.keep = false
|   |   response.headers = []
|   |   _ ^= refuseWith(response, status)
|
|   [result<void>]refuseWith(Response: response, i32: status) @private
|   |   response.status = status
|   |   response.wrong = ""
|   |   return response.send(cstr(status) + " " + reason(status) + "\n")
|
|   // The values of all fields with this name in any letter case
|   [array<string>]fields(array<string>: headers, string: name) @private
|   |   string prefix = strings.lower(name) + ":"
|   |   array<string> found = []
|   |   for line in headers
|   |   |   i32 rest = len(line) - len(prefix)
|   |   |   if rest >= 0 and strings.startsWith(strings.lower(line), prefix)
|   |   |   |   push(found, strings.trim(strings.substr(line, len(prefix), rest)))
|   |   return found
|
|   [i1]isToken(string: text) @private @pure
|   |   for c in text
|   |   |   i1 good = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9')
|   |   |   if !good and strings.indexOf("!#$%&'*+-.^_`|~", cstr(c)) < 0: return false
|   |   return len(text) > 0
|
|   [i1]isValue(string: text) @private @pure
|   |   for c in text
|   |   |   u8 code = c->u8
|   |   |   if (code < 32 and code != 9) or code == 127: return false
|   |   return true
|
|   [string]hex(i32: n) @private @pure
|   |   string digits = "0123456789abcdef"
|   |   string text = ""
|   |   i32 rest = n
|   |   while rest > 0
|   |   |   text = strings.substr(digits, rest % 16, 1) + text
|   |   |   rest = rest / 16
|   |   return text
|
|   // "Sat, 26 Dec 2026 09:30:00 GMT", or "" if the clock of the system shows an impossible time
|   [string]date(time.Timestamp: at) @private
|   |   time.Timestamp zone = at.withOffset(0)
|   |   result<string> whole = zone.rfc3339(0)
|   |   if !whole.ok: return ""
|   |   string t = whole.value
|   |   if len(t) < 19: return ""
|   |   i64 seconds = at.unixMillis() / 1000
|   |   i32 day = ((seconds / 86400 + 4) % 7)->i32
|   |   i32 month = (t[5]->i32 - 48) * 10 + t[6]->i32 - 49
|   |   if day < 0 or day > 6 or month < 0 or month > 11: return ""
|   |   return strings.substr("SunMonTueWedThuFriSat", day * 3, 3) + ", " + strings.substr(t, 8, 2) + " " + strings.substr("JanFebMarAprMayJunJulAugSepOctNovDec", month * 3, 3) + " " + strings.substr(t, 0, 4) + " " + strings.substr(t, 11, 8) + " GMT"
|
|   [string]reason(i32: status) @private @pure
|   |   map<i32, string> names = {200: "OK", 201: "Created", 202: "Accepted", 204: "No Content", 206: "Partial Content", 301: "Moved Permanently", 302: "Found", 303: "See Other", 304: "Not Modified", 307: "Temporary Redirect", 308: "Permanent Redirect", 400: "Bad Request", 401: "Unauthorized", 403: "Forbidden", 404: "Not Found", 405: "Method Not Allowed", 408: "Request Timeout", 409: "Conflict", 410: "Gone", 411: "Length Required", 412: "Precondition Failed", 413: "Content Too Large", 415: "Unsupported Media Type", 417: "Expectation Failed", 422: "Unprocessable Content", 429: "Too Many Requests", 431: "Request Header Fields Too Large", 500: "Internal Server Error", 501: "Not Implemented", 502: "Bad Gateway", 503: "Service Unavailable", 504: "Gateway Timeout", 505: "HTTP Version Not Supported"}
|   |   if has(names, status): return names[status]
|   |   return "Status"
