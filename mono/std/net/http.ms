// HTTP and HTTPS client on libcurl. http.get and http.request read the whole answer, http.open and http.upload work in parts
use mono.core.strings, mono.net.socket, mono.net.url

// HTTP and HTTPS client. The code of a failed result is one of http.Error
[namespace]http
|   // The code of a failed result
|   [enum]Error
|   |   Invalid = 1         // a bad URL, method or header, nothing was sent
|   |   Failed = 2          // no connection, or it broke
|   |   Limit = 3           // a size limit, or a malformed answer
|   |   TimedOut = 4
|   |   Tls = 5             // the certificate or the handshake
|   |   Canceled = 6        // Request.stop, or the stream was closed
|   |   Redirect = 7        // the redirect policy forbids the next step
|
|   // Defaults are the limits of http.get. A field with a time is in milliseconds, 0 means no limit
|   [struct]Request
|   |   string method = "GET"
|   |   string url = ""
|   |   array<string> headers = []         // "Name: value". A name can repeat
|   |   array<u8> body = []
|   |   i32 connectTimeout = 3000          // DNS, connection and TLS handshake
|   |   i32 timeout = 5000                 // the whole exchange with all redirects, reading of a stream included
|   |   i32 idleTimeout = 0                // a wait during which no byte moves
|   |   i32 maxHeaders = 65536             // bytes of headers, separately for the request and the answer
|   |   i64 maxBody = 8388608              // the same for bodies, -1 for no limit
|   |   i32 maxRedirects = 0               // 0 returns the redirect itself
|   |   i1 allowDowngrade = false          // follow a redirect from https to http
|   |   NetCancel stop = NetCancel()       // stop.cancel() in another task ends the exchange
|   |   string unixSocket = ""             // path of a Unix socket to connect to. The URL still gives the path and Host
|   |
|   |   // Adds a header. A name can repeat
|   |   [void]header(string: name, string: value)
|   |   |   // The check only tells the verifier that the array can still grow
|   |   |   if len(self.headers) < 2147483647: push(self.headers, name + ": " + value)
|   |
|   |   // Sets the body to this text
|   |   [void]text(string: text)
|   |   |   self.body = ms_bytes_from_string(text)
|   |
|   |   // Sets the body to this text and adds Content-Type: application/json
|   |   [void]json(string: text)
|   |   |   self.header("Content-Type", "application/json")
|   |   |   self.text(text)
|
|   // A whole answer of the server. A status like 404 is an answer too and not an error
|   [struct]Response
|   |   i32 status = 0
|   |   array<string> headers = []
|   |   array<u8> body = []
|   |   string url = ""                    // where the answer came from, after redirects
|   |
|   |   // The body as a string. Broken UTF-8 and a zero byte are errors
|   |   [result<string>]text()
|   |   |   return ms_bytes_to_string(self.body)
|   |
|   |   // The first field with this name in any letter case
|   |   [result<string>]header(string: name)
|   |   |   return http.first(self.headers, name)
|   |
|   |   // All values of the header with this name in any letter case
|   |   [array<string>]all(string: name)
|   |   |   return http.values(self.headers, name)
|
|   // An answer whose body has not been read yet. Close it when done, also after an error. Copies share one transfer
|   [struct]Stream
|   |   i32 status = 0
|   |   array<string> headers = []         // read adds the trailers at the end of the body
|   |   string url = ""
|   |   ptr<void> handle = null @private
|   |
|   |   // The first value of the header with this name in any letter case
|   |   [result<string>]header(string: name)
|   |   |   return http.first(self.headers, name)
|   |
|   |   // All values of the header with this name in any letter case
|   |   [array<string>]all(string: name)
|   |   |   return http.values(self.headers, name)
|   |
|   |   // Number of bytes put into the buffer, 0 at the end of the body
|   |   [result<i32>]read(array<u8>: buffer)
|   |   |   i32 n = ms_http_read(self.handle, buffer)?
|   |   |   if n == 0 and len(buffer) > 0: ms_http_headers(self.handle, self.headers)
|   |   |   return ok(n)
|   |
|   |   // The rest of the body
|   |   [result<array<u8>>]readAll()
|   |   |   array<u8> body = []
|   |   |   ms_http_read_all(self.handle, body)?
|   |   |   ms_http_headers(self.handle, self.headers)
|   |   |   return ok(body)
|   |
|   |   // Ends the exchange and frees the connection. Call it even if the body was not read to the end
|   |   [void]close()
|   |   |   ms_http_close(self.handle)
|
|   // A request whose body is sent in parts. finish returns the answer. Close it if finish was not reached
|   [struct]Upload
|   |   string url = ""
|   |   ptr<void> handle = null @private
|   |
|   |   // Returns when the bytes have left, so a slow server slows the writer down
|   |   [result<void>]write(array<u8>: bytes)
|   |   |   ms_http_write(self.handle, bytes, 0)?
|   |   |   return ok()
|   |
|   |   // Sends the next part of the body as text
|   |   [result<void>]write(string: text)
|   |   |   return self.write(ms_bytes_from_string(text))
|   |
|   |   // Ends the body and waits for the headers of the answer. Close the returned stream
|   |   [result<Stream>]finish()
|   |   |   ms_http_write(self.handle, [], 1)?
|   |   |   return http.answered(self.handle, self.url)
|   |
|   |   // Gives up the request
|   |   [void]close()
|   |   |   ms_http_close(self.handle)
|
|   // Sends a request with the default limits and reads the whole answer. headers holds lines "Name: value"
|   [result<Response>]request(string: method, string: url, array<string>: headers, array<u8>: body)
|   |   Request r = Request()
|   |   r.method = method
|   |   r.url = url
|   |   r.headers = headers
|   |   r.body = body
|   |   return send(r)
|
|   // Sends a GET request with the default limits and reads the whole answer
|   [result<Response>]get(string: url)
|   |   return request("GET", url, [], [])
|
|   // Sends the request and reads the whole answer
|   [result<Response>]send(Request: request)
|   |   Stream stream = exchange(request, false)?
|   |   result<array<u8>> body = stream.readAll()
|   |   stream.close()
|   |   if !body.ok: return err(body.code, body.error)
|   |   Response response = Response()
|   |   response.status = stream.status
|   |   response.headers = stream.headers
|   |   response.url = stream.url
|   |   response.body = body.value
|   |   return ok(response)
|
|   // Sends the request and returns after the headers. The body is read in parts
|   [result<Stream>]open(Request: request)
|   |   return exchange(request, true)
|
|   // Sends the headers. The body follows through write: length bytes, or -1 if the size is not known yet.
|   // Redirects are returned, not followed: the body cannot be sent twice
|   [result<Upload>]upload(Request: request, i64: length)
|   |   if len(request.body) > 0 or length < -1: return err(1, "http: invalid request")
|   |   Upload upload = Upload()
|   |   upload.url = request.url
|   |   upload.handle = start(request, request.method, request.url, request.headers, [], 1, length, true, sockets.deadline(request.timeout))?
|   |   return ok(upload)
|
|   // The redirect policy of RFC 9110, section 15.4
|   [result<Stream>]exchange(Request: request, i1: streaming) @private
|   |   if request.timeout < 0 or request.maxRedirects < 0: return err(1, "http: invalid request")
|   |   i64 deadline = sockets.deadline(request.timeout)
|   |   string method = request.method
|   |   string address = request.url
|   |   array<string> headers = request.headers
|   |   array<u8> body = request.body
|   |   i32 steps = 0
|   |   while true
|   |   |   ptr<void> handle = start(request, method, address, headers, body, 0, -1, streaming, deadline)?
|   |   |   Stream stream = answered(handle, address)?
|   |   |   if request.maxRedirects == 0 or !redirects(stream.status): return ok(stream)
|   |   |   result<string> location = stream.header("Location")
|   |   |   if !location.ok: return ok(stream)
|   |   |   stream.close()
|   |   |   // The next address may belong to another server than the one behind the socket
|   |   |   if len(request.unixSocket) > 0: return err(7, "http: redirect over a Unix socket")
|   |   |   if steps >= request.maxRedirects: return err(7, "http: too many redirects")
|   |   |   steps += 1
|   |   |   result<url.Url> next = follow(address, location.value, request.allowDowngrade)
|   |   |   if !next.ok: return err(next.code, next.error)
|   |   |   url.Url target = next.value
|   |   |   // Secrets for one site must not reach another
|   |   |   url.Url source = url.parse(url.repair(address))?
|   |   |   if !target.sameOrigin(source): headers = without(headers, ["Authorization", "Cookie", "Proxy-Authorization"])
|   |   |   if (stream.status == 303 and method != "HEAD") or (stream.status <= 302 and method == "POST")
|   |   |   |   method = "GET"
|   |   |   |   body = []
|   |   |   |   headers = without(headers, ["Content-Type", "Content-Encoding", "Content-Language", "Content-Location"])
|   |   |   address = target.text()
|   |   return err("unreachable")
|
|   [i1]redirects(i32: status) @private @pure
|   |   return status == 301 or status == 302 or status == 303 or status == 307 or status == 308
|
|   [result<url.Url>]follow(string: address, string: location, i1: allowDowngrade) @private
|   |   result<url.Url> base = url.parse(url.repair(address))
|   |   if !base.ok: return err(7, "http: invalid redirect")
|   |   result<url.Url> next = url.resolve(base.value, url.repair(location))
|   |   if !next.ok: return err(7, "http: invalid redirect")
|   |   url.Url target = next.value
|   |   if target.scheme != "http" and target.scheme != "https": return err(7, "http: redirect to another protocol")
|   |   if len(target.user) > 0 or len(target.host) == 0: return err(7, "http: invalid redirect")
|   |   if base.value.scheme == "https" and target.scheme == "http" and !allowDowngrade: return err(7, "http: redirect from https to http")
|   |   return ok(target)
|
|   [result<ptr<void>>]start(Request: request, string: method, string: address, array<string>: headers, array<u8>: body, i32: upload, i64: length, i1: streaming, i64: deadline) @private
|   |   ptr<void> handle = ms_http_new()
|   |   ms_http_start(handle, method, address, request.unixSocket, headers, body, upload, length, streaming->i32, request.connectTimeout, deadline, request.idleTimeout, request.maxHeaders, request.maxBody, request.stop.raw())?
|   |   return ok(handle)
|
|   // Waits for the headers. After an error the transfer is closed
|   [result<Stream>]answered(ptr<void>: handle, string: address) @private
|   |   result<i32> status = ms_http_status(handle)
|   |   if !status.ok
|   |   |   ms_http_close(handle)
|   |   |   return err(status.code, status.error)
|   |   Stream stream = Stream()
|   |   stream.handle = handle
|   |   stream.status = status.value
|   |   stream.url = address
|   |   ms_http_headers(handle, stream.headers)
|   |   return ok(stream)
|
|   // The values of all fields with this name in any letter case, without the spaces around them
|   [array<string>]values(array<string>: headers, string: name)
|   |   string prefix = strings.lower(name) + ":"
|   |   array<string> found = []
|   |   for line in headers
|   |   |   i32 rest = len(line) - len(prefix)
|   |   |   if rest >= 0 and strings.startsWith(strings.lower(line), prefix)
|   |   |   |   push(found, strings.trim(strings.substr(line, len(prefix), rest)))
|   |   return found
|
|   [result<string>]first(array<string>: headers, string: name) @private
|   |   array<string> found = values(headers, name)
|   |   if len(found) == 0: return err("http: no header " + name)
|   |   return ok(found[0])
|
|   [array<string>]without(array<string>: headers, array<string>: names) @private
|   |   array<string> kept = []
|   |   for line in headers
|   |   |   i1 dropped = false
|   |   |   for name in names
|   |   |   |   if strings.startsWith(strings.lower(line), strings.lower(name) + ":"): dropped = true
|   |   |   if !dropped: push(kept, line)
|   |   return kept
