// URL by RFC 3986: url.parse, url.resolve and query parameters. Nothing here touches the network
use mono.core.strings, mono.core.parse

// URL by RFC 3986: parsing, relative references and query parameters. Nothing here touches the network
[namespace]url
|   // One query parameter
|   [struct]Param
|   |   string key = ""
|   |   string value = ""
|
|   // Query parameters in order. A key can repeat. Keys and values are plain text, the encoding is done by parseQuery and text
|   [struct]Query
|   |   array<Param> items = []
|   |
|   |   // Whether there is a parameter with this key
|   |   [i1]has(string: key) @pure
|   |   |   for item in self.items
|   |   |   |   if item.key == key: return true
|   |   |   return false
|   |
|   |   // The first value of the key
|   |   [result<string>]get(string: key)
|   |   |   for item in self.items
|   |   |   |   if item.key == key: return ok(item.value)
|   |   |   return err("no parameter '" + key + "'")
|   |
|   |   // All values of the key in order
|   |   [array<string>]all(string: key)
|   |   |   array<string> values = []
|   |   |   for item in self.items
|   |   |   |   if item.key == key: push(values, item.value)
|   |   |   return values
|   |
|   |   // Adds a parameter to the end, even if the key is already there
|   |   [void]add(string: key, string: value)
|   |   |   Param item = Param()
|   |   |   item.key = key
|   |   |   item.value = value
|   |   |   // The check only tells the verifier that the array can still grow
|   |   |   if len(self.items) < 2147483647: push(self.items, item)
|   |
|   |   // Removes all parameters with this key
|   |   [void]remove(string: key)
|   |   |   array<Param> kept = []
|   |   |   for item in self.items
|   |   |   |   if item.key != key: push(kept, item)
|   |   |   self.items = kept
|   |
|   |   // Replaces all values of the key with one, at the end
|   |   [void]set(string: key, string: value)
|   |   |   self.remove(key)
|   |   |   self.add(key, value)
|   |
|   |   // "a=1&a=2", percent-encoded, without "?"
|   |   [string]text()
|   |   |   StringBuilder out = StringBuilder()
|   |   |   for item in self.items
|   |   |   |   if out.length() > 0: out.append("&")
|   |   |   |   out.append(url.encode(item.key) + "=" + url.encode(item.value))
|   |   |   return out.build()
|
|   // user, path, query and fragment stay percent-encoded, exactly as they were written. scheme and host are in lower case
|   [struct]Url
|   |   string scheme = ""         // "" for a relative reference
|   |   string user = ""           // "name:password" before "@"
|   |   string host = ""           // an IPv6 address has no brackets here, like in tcp.connect
|   |   i32 port = -1              // -1: not written
|   |   string path = ""
|   |   string query = ""          // without "?"
|   |   string fragment = ""       // without "#"
|   |   // "http://a?" and "http://a" are different URLs, so an empty part remembers that it was there
|   |   i1 authority = false @private
|   |   i1 queried = false @private
|   |   i1 marked = false @private
|   |
|   |   // Whether the URL has a scheme. Only such a URL can be requested
|   |   [i1]isAbsolute() @pure
|   |   |   return len(self.scheme) > 0
|   |
|   |   // The written port or the usual one for the scheme, -1 if neither is known
|   |   [i32]effectivePort() @pure
|   |   |   if self.port >= 0: return self.port
|   |   |   if self.scheme == "http" or self.scheme == "ws": return 80
|   |   |   if self.scheme == "https" or self.scheme == "wss": return 443
|   |   |   return -1
|   |
|   |   // "host", "host:8080" or "[::1]:8080"
|   |   [string]hostPort()
|   |   |   string text = self.host
|   |   |   if url.find(text, ':') >= 0: text = "[" + text + "]"
|   |   |   if self.port >= 0: text += ":" + cstr(self.port)
|   |   |   return text
|   |
|   |   // Same scheme, host and port: a browser would call it one origin
|   |   [i1]sameOrigin(Url: other)
|   |   |   return self.scheme == other.scheme and self.host == other.host and self.effectivePort() == other.effectivePort()
|   |
|   |   // What an HTTP request line holds: "/path?query"
|   |   [string]target()
|   |   |   string text = self.path
|   |   |   if len(text) == 0 or text[0] != '/': text = "/" + text
|   |   |   if self.queried or len(self.query) > 0: text += "?" + self.query
|   |   |   return text
|   |
|   |   // The query as decoded parameters. Broken percent-encoding is an error
|   |   [result<Query>]params()
|   |   |   return url.parseQuery(self.query)
|   |
|   |   // Replaces the query with these parameters
|   |   [void]setParams(Query: params)
|   |   |   self.query = params.text()
|   |   |   self.queried = len(self.query) > 0
|   |
|   |   // Decoded parts of the path: "/a%2Fb/c" gives "a/b" and "c"
|   |   [result<array<string>>]segments()
|   |   |   array<string> parts = []
|   |   |   if len(self.path) == 0: return ok(parts)
|   |   |   string path = self.path
|   |   |   if path[0] == '/': path = url.slice(path, 1, len(path))
|   |   |   for part in url.cut(path, '/')
|   |   |   |   push(parts, url.decode(part)?)
|   |   |   return ok(parts)
|   |
|   |   // The whole URL as text
|   |   [string]text()
|   |   |   string text = ""
|   |   |   if len(self.scheme) > 0: text = self.scheme + ":"
|   |   |   string path = self.path
|   |   |   // "/." and "./" keep such a path from reading as a host or as a scheme
|   |   |   if self.authority or len(self.host) > 0
|   |   |   |   text += "//"
|   |   |   |   if len(self.user) > 0: text += self.user + "@"
|   |   |   |   text += self.hostPort()
|   |   |   |   if len(path) > 0 and path[0] != '/': path = "/" + path
|   |   |   else if strings.startsWith(path, "//"): path = "/." + path
|   |   |   else if len(self.scheme) == 0 and url.find(url.before(path, '/'), ':') >= 0: path = "./" + path
|   |   |   text += path
|   |   |   if self.queried or len(self.query) > 0: text += "?" + self.query
|   |   |   if self.marked or len(self.fragment) > 0: text += "#" + self.fragment
|   |   |   return text
|
|   // An absolute URL or a relative reference such as "../a?b=1". Spaces, control characters, "\\" and bytes outside
|   // ASCII are errors, not silently repaired: encode them first
|   [result<Url>]parse(string: text)
|   |   for i in range(len(text))
|   |   |   i32 c = byteAt(text, i)
|   |   |   if c <= 32 or c >= 127 or c == 92 or c == 34 or c == 60 or c == 62 or c == 94 or c == 96 or (c >= 123 and c <= 125)
|   |   |   |   return err("url: invalid character at " + i)
|   |   |   if c == 37 and hexAt(text, i + 1) < 0: return err("url: invalid percent-encoding at " + i)
|   |   Url u = Url()
|   |   string rest = text
|   |
|   |   i32 at = find(rest, '#')
|   |   if at >= 0
|   |   |   u.fragment = after(rest, at + 1)
|   |   |   u.marked = true
|   |   |   rest = slice(rest, 0, at)
|   |   at = find(rest, '?')
|   |   if at >= 0
|   |   |   u.query = after(rest, at + 1)
|   |   |   u.queried = true
|   |   |   rest = slice(rest, 0, at)
|   |   if find(u.fragment, '#') >= 0: return err("url: '#' inside the fragment")
|   |   // Brackets belong to an IPv6 host only
|   |   if bracket(u.query) or bracket(u.fragment): return err("url: brackets outside the host")
|   |   at = find(rest, ':')
|   |   i32 slash = find(rest, '/')
|   |   if at >= 0 and (slash < 0 or at < slash)
|   |   |   u.scheme = strings.lower(slice(rest, 0, at))
|   |   |   if !validScheme(u.scheme): return err("url: invalid scheme")
|   |   |   rest = after(rest, at + 1)
|   |   if strings.startsWith(rest, "//")
|   |   |   rest = after(rest, 2)
|   |   |   slash = find(rest, '/')
|   |   |   string authority = rest
|   |   |   if slash >= 0
|   |   |   |   authority = slice(rest, 0, slash)
|   |   |   |   rest = after(rest, slash)
|   |   |   else: rest = ""
|   |   |   readAuthority(u, authority)?
|   |   if bracket(rest): return err("url: brackets outside the host")
|   |   u.path = rest
|   |   return ok(u)
|
|   // The address that a link with this text has on the page base. RFC 3986, section 5.2
|   [result<Url>]resolve(Url: base, string: reference)
|   |   if !base.isAbsolute(): return err("url: the base is not absolute")
|   |   Url r = parse(reference)?
|   |   if r.isAbsolute()
|   |   |   r.path = withoutDots(r.path)
|   |   |   return ok(r)
|   |   r.scheme = base.scheme
|   |   if r.authority
|   |   |   r.path = withoutDots(r.path)
|   |   |   return ok(r)
|   |   r.authority = base.authority or len(base.host) > 0
|   |   r.user = base.user
|   |   r.host = base.host
|   |   r.port = base.port
|   |   if len(r.path) == 0
|   |   |   r.path = base.path
|   |   |   if !r.queried
|   |   |   |   r.query = base.query
|   |   |   |   r.queried = base.queried
|   |   |   return ok(r)
|   |   if r.path[0] != '/'
|   |   |   i32 last = -1
|   |   |   for i in range(len(base.path))
|   |   |   |   if base.path[i] == '/': last = i
|   |   |   if last >= 0: r.path = slice(base.path, 0, last + 1) + r.path
|   |   |   else if r.authority: r.path = "/" + r.path
|   |   r.path = withoutDots(r.path)
|   |   return ok(r)
|
|   // Encodes everything except letters, digits and "-._~", so the result is safe in any part of a URL
|   [string]encode(string: text)
|   |   return encodeExcept(text, "-._~")
|
|   // One part of a path: "/" is encoded, characters with no meaning there are left readable
|   [string]encodeSegment(string: text)
|   |   return encodeExcept(text, "-._~!$&'()*+,;=:@")
|
|   // Encodes only what parse rejects, such as spaces and letters outside ASCII. For links written by hand or by a server
|   [string]repair(string: text)
|   |   return encodeExcept(text, "-._~!$&'()*+,;=:@/?#[]%")
|
|   // Undoes the encoding. Bad "%", a zero byte or text that is not UTF-8 is an error. "+" stays "+"
|   [result<string>]decode(string: text)
|   |   return decoded(text, false)
|
|   // "a=1&a=2&b" without "?". Here "+" means a space, as HTML forms write it. A key without "=" has the value ""
|   [result<Query>]parseQuery(string: text)
|   |   Query query = Query()
|   |   for part in cut(text, '&')
|   |   |   if len(part) == 0: continue
|   |   |   i32 at = find(part, '=')
|   |   |   if at < 0: query.add(decoded(part, true)?, "")
|   |   |   else: query.add(decoded(slice(part, 0, at), true)?, decoded(after(part, at + 1), true)?)
|   |   return ok(query)
|
|   [result<void>]readAuthority(Url: u, string: text) @private
|   |   u.authority = true
|   |   string rest = text
|   |   i32 at = -1
|   |   for i in range(len(rest))
|   |   |   if rest[i] == '@'
|   |   |   |   if at >= 0: return err("url: '@' inside the user name")
|   |   |   |   at = i
|   |   if at >= 0
|   |   |   u.user = slice(rest, 0, at)
|   |   |   if bracket(u.user): return err("url: brackets outside the host")
|   |   |   rest = after(rest, at + 1)
|   |   string port = ""
|   |   if strings.startsWith(rest, "[")
|   |   |   i32 end = find(rest, ']')
|   |   |   if end < 0: return err("url: missing ']'")
|   |   |   u.host = strings.lower(slice(rest, 1, end))
|   |   |   if find(u.host, ':') < 0: return err("url: invalid IPv6 address")
|   |   |   for i in range(len(u.host))
|   |   |   |   if hexDigit(byteAt(u.host, i)) < 0 and u.host[i] != ':' and u.host[i] != '.': return err("url: invalid IPv6 address")
|   |   |   port = after(rest, end + 1)
|   |   |   if len(port) > 0 and port[0] != ':': return err("url: invalid host")
|   |   else
|   |   |   i32 colon = find(rest, ':')
|   |   |   if colon >= 0
|   |   |   |   port = after(rest, colon)
|   |   |   |   rest = slice(rest, 0, colon)
|   |   |   for i in range(len(rest))
|   |   |   |   if !unreserved(byteAt(rest, i)) and find("!$&'()*+,;=", rest[i]) < 0: return err("url: invalid host")
|   |   |   u.host = strings.lower(rest)
|   |   if len(port) > 1
|   |   |   string digits = after(port, 1)
|   |   |   if len(digits) > 5: return err("url: invalid port")
|   |   |   i32 number = 0
|   |   |   for i in range(len(digits))
|   |   |   |   if digits[i] < '0' or digits[i] > '9': return err("url: invalid port")
|   |   |   |   number = number * 10 + byteAt(digits, i) - 48
|   |   |   if number > 65535: return err("url: invalid port")
|   |   |   u.port = number
|   |   return ok()
|
|   // Removes "." and ".." from a path. RFC 3986, section 5.2.4
|   [string]withoutDots(string: path) @private
|   |   if len(path) == 0: return path
|   |   i1 rooted = path[0] == '/'
|   |   string rest = path
|   |   if rooted: rest = after(path, 1)
|   |   array<string> parts = cut(rest, '/')
|   |   array<string> kept = []
|   |   for i in range(len(parts))
|   |   |   string part = parts[i]
|   |   |   i1 last = i == len(parts) - 1
|   |   |   if part == "." or part == ".."
|   |   |   |   if part == ".." and len(kept) > 0: pop(kept)
|   |   |   |   if last: push(kept, "")
|   |   |   else: push(kept, part)
|   |   string out = ""
|   |   for i in range(len(kept))
|   |   |   if i > 0 or rooted: out += "/"
|   |   |   out += kept[i]
|   |   return out
|
|   // The pieces between separators, at least one
|   [array<string>]cut(string: text, char: separator) @private
|   |   array<string> parts = []
|   |   i32 start = 0
|   |   for i in range(len(text))
|   |   |   if text[i] == separator
|   |   |   |   push(parts, slice(text, start, i))
|   |   |   |   start = i + 1
|   |   // The check only tells the verifier that the array can still grow
|   |   if len(parts) < 2147483647: push(parts, slice(text, start, len(text)))
|   |   return parts
|
|   [i32]find(string: text, char: c) @private @pure
|   |   for i in range(len(text))
|   |   |   if text[i] == c: return i
|   |   return -1
|
|   [i1]bracket(string: text) @private @pure
|   |   return find(text, '[') >= 0 or find(text, ']') >= 0
|
|   [string]before(string: text, char: c) @private @pure
|   |   i32 at = find(text, c)
|   |   if at < 0: return text
|   |   return slice(text, 0, at)
|
|   // Bytes from start to end. The check is always false here, it lets the verifier prove every caller at once
|   [string]slice(string: text, i32: start, i32: end) @private @pure
|   |   if start < 0 or end < start or end > len(text): return ""
|   |   return strings.substr(text, start, end - start)
|
|   [string]after(string: text, i32: start) @private @pure
|   |   return slice(text, start, len(text))
|
|   [i32]byteAt(string: text, i32: i) @private @pure
|   |   if i < 0 or i >= len(text): return -1
|   |   return text[i]->i32 band 255
|
|   [i32]hexDigit(i32: c) @private @pure
|   |   if c >= 48 and c <= 57: return c - 48
|   |   if c >= 65 and c <= 70: return c - 55
|   |   if c >= 97 and c <= 102: return c - 87
|   |   return -1
|
|   // The number in two hex digits or -1
|   [i32]hexAt(string: text, i32: i) @private @pure
|   |   if i < 0 or i >= len(text) - 1: return -1
|   |   i32 high = hexDigit(byteAt(text, i))
|   |   i32 low = hexDigit(byteAt(text, i + 1))
|   |   if high < 0 or low < 0: return -1
|   |   return high * 16 + low
|
|   [i1]unreserved(i32: c) @private @pure
|   |   if (c >= 48 and c <= 57) or (c >= 65 and c <= 90) or (c >= 97 and c <= 122): return true
|   |   return c == 45 or c == 46 or c == 95 or c == 126
|
|   [i1]validScheme(string: text) @private @pure
|   |   if len(text) == 0: return false
|   |   for i in range(len(text))
|   |   |   i32 c = byteAt(text, i)
|   |   |   i1 letter = c >= 97 and c <= 122
|   |   |   if i == 0 and !letter: return false
|   |   |   if !letter and !(c >= 48 and c <= 57) and c != 43 and c != 45 and c != 46: return false
|   |   return true
|
|   [string]encodeExcept(string: text, string: kept) @private
|   |   array<char> out = []
|   |   for i in range(len(text))
|   |   |   i32 c = byteAt(text, i)
|   |   |   // Never true for a string that fits into memory, needed by the verifier
|   |   |   if len(out) > 2147483640: return ""
|   |   |   if unreserved(c) or find(kept, text[i]) >= 0: push(out, text[i])
|   |   |   else
|   |   |   |   push(out, '%')
|   |   |   |   push(out, digit(c / 16))
|   |   |   |   push(out, digit(c % 16))
|   |   return cstr(out)
|
|   [char]digit(i32: n) @private @pure
|   |   string digits = "0123456789ABCDEF"
|   |   if n < 0 or n >= len(digits): return '0'
|   |   return digits[n]
|
|   [result<string>]decoded(string: text, i1: plusIsSpace) @private
|   |   array<u8> bytes = []
|   |   i32 i = 0
|   |   while i >= 0 and i < len(text)
|   |   |   i32 c = byteAt(text, i)
|   |   |   if c == 37
|   |   |   |   c = hexAt(text, i + 1)
|   |   |   |   if c < 0: return err("url: invalid percent-encoding at " + i)
|   |   |   |   i += 2
|   |   |   else if c == 43 and plusIsSpace: c = 32
|   |   |   if len(bytes) < 2147483647: push(bytes, c->u8)
|   |   |   i += 1
|   |   return ms_bytes_to_string(bytes)
