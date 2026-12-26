// Read-only client of Docker Engine over its Unix socket
use
|> mono.core.parse
|> mono.core.strings
|> mono.json
|> mono.net.http
|> mono.tests

// Codes of a failed result that come from this package. Codes below 100 are http.Error: the daemon gave no answer.
// Codes from 100 to 599 are the HTTP status of its answer, the text is the message of the daemon
[enum]Error
|   Malformed = 1001        // the answer is not what Docker Engine sends
|   Incompatible = 1002     // the client and the daemon have no common API version
|   Host = 1003             // DOCKER_HOST does not name a local socket

// A version of the Engine API
[struct]ApiVersion
|   i32 major = 0
|   i32 minor = 0
|
|   // The version as in "1.43"
|   [string]text() @pure
|   |   return "" + self.major + "." + self.minor
|
|   // Whether this version is older than the other. The parts are compared as numbers: 1.9 is older than 1.10
|   [i1]before(ApiVersion: other) @pure
|   |   if self.major != other.major: return self.major < other.major
|   |   return self.minor < other.minor

// What the daemon says about itself
[struct]Version
|   string engine = ""                      // the release of Docker Engine, "29.10.2"
|   ApiVersion api = ApiVersion()           // the newest API it speaks
|   ApiVersion minApi = ApiVersion()        // the oldest one

// One container of the list
[struct]Container
|   string id = ""
|   array<string> names = []                // as Docker gives them, with a slash in front. Can be empty
|   string image = ""
|   string state = ""                       // created, running, paused, restarting, removing, exited or dead
|
|   // The first name without the slash, or an empty string
|   [string]name() @pure
|   |   if len(self.names) == 0: return ""
|   |   string first = self.names[0]
|   |   if strings.startsWith(first, "/"): return strings.substr(first, 1, len(first) - 1)
|   |   return first

// A client of one daemon. The first call that needs an API version agrees on it, and the client keeps it
[struct]Client
|   string socket = ""                      // path of the Unix socket
|   i32 timeout = 5000                      // milliseconds for each request, 0 means no limit
|   string agreed = "" @private
|
|   // Connects nothing yet
|   [void]init(string: socket)
|   |   self.socket = socket
|
|   // Checks that the daemon answers
|   [result<void>]ping()
|   |   if self.read("/_ping")? != "OK": return err(1001, "docker: unexpected answer to ping")
|   |   return ok()
|
|   // The versions of the daemon. Works with a daemon of any API version
|   [result<Version>]version()
|   |   return versionFrom(self.read("/version")?)
|
|   // The newest API version that both sides speak. Error 1002 if there is none
|   [result<string>]apiVersion()
|   |   if self.agreed == ""
|   |   |   Version daemon = self.version()?
|   |   |   ApiVersion common = agree(oldest(), newest(), daemon.minApi, daemon.api)?
|   |   |   self.agreed = common.text()
|   |   return ok(self.agreed)
|
|   // Running containers, or with all = true the stopped ones too
|   [result<array<Container>>]containers(i1: all)
|   |   string query = "?all=0"
|   |   if all: query = "?all=1"
|   |   string version = self.apiVersion()?
|   |   return containersFrom(self.read("/v" + version + "/containers/json" + query)?)
|
|   // The body of a successful answer
|   [result<string>]read(string: path) @private
|   |   // Without a socket the request would go to localhost over TCP
|   |   if self.socket == "": return err(1, "docker: no socket path")
|   |   http.Request request = http.Request()
|   |   request.unixSocket = self.socket
|   |   request.url = "http://localhost" + path
|   |   request.timeout = self.timeout
|   |   http.Response response = http.send(request)?
|   |   result<string> body = response.text()
|   |   if response.status != 200: return err(response.status, messageFrom(response.status, body))
|   |   if !body.ok: return err(1001, "docker: " + body.error)
|   |   return body

// The API versions this package was written for. MinAPIVersion appeared in 1.25
[ApiVersion]oldest() @private
|   ApiVersion v = ApiVersion()
|   v.major = 1
|   v.minor = 25
|   return v

[ApiVersion]newest() @private
|   ApiVersion v = ApiVersion()
|   v.major = 1
|   v.minor = 57
|   return v

[result<ApiVersion>]agree(ApiVersion: clientMin, ApiVersion: clientMax, ApiVersion: daemonMin, ApiVersion: daemonMax) @private
|   ApiVersion common = clientMax
|   if daemonMax.before(clientMax): common = daemonMax
|   if common.before(clientMin) or common.before(daemonMin)
|   |   string client = clientMin.text() + " to " + clientMax.text()
|   |   return err(1002, "docker: no common API version: the client speaks " + client + ", the daemon " + daemonMin.text() + " to " + daemonMax.text())
|   return ok(common)

[result<ApiVersion>]parseVersion(string: text) @private
|   array<string> parts = strings.split(text, ".")
|   if len(parts) != 2: return err(1001, "docker: malformed API version")
|   result<u16> major = parse.uint16(parts[0])
|   result<u16> minor = parse.uint16(parts[1])
|   if !major.ok or !minor.ok: return err(1001, "docker: malformed API version")
|   ApiVersion v = ApiVersion()
|   v.major = major.value->i32
|   v.minor = minor.value->i32
|   return ok(v)

[result<json.Value>]parseBody(string: body) @private
|   result<json.Value> root = json.parse(body)
|   if !root.ok: return err(1001, "docker: " + root.error)
|   return root

[result<string>]textField(json.Value: item, string: key) @private
|   result<json.Value> field = item.get(key)
|   if !field.ok: return err(1001, "docker: no field " + key)
|   result<string> text = field.value.asString()
|   if !text.ok: return err(1001, "docker: field " + key + " is not a string")
|   return text

[result<Version>]versionFrom(string: body) @private
|   json.Value root = parseBody(body)?
|   Version v = Version()
|   v.engine = textField(root, "Version")?
|   v.api = parseVersion(textField(root, "ApiVersion")?)?
|   v.minApi = parseVersion(textField(root, "MinAPIVersion")?)?
|   return ok(v)

[result<array<Container>>]containersFrom(string: body) @private
|   json.Value root = parseBody(body)?
|   if root.kind != json.Kind.Array: return err(1001, "docker: the list of containers is not an array")
|   array<Container> found = []
|   for item in root.items
|   |   Container c = Container()
|   |   c.id = textField(item, "Id")?
|   |   c.image = textField(item, "Image")?
|   |   c.state = textField(item, "State")?
|   |   c.names = namesFrom(item)?
|   |   push(found, c)
|   return ok(found)

// An empty list can also be written as null
[result<array<string>>]namesFrom(json.Value: item) @private
|   array<string> names = []
|   result<json.Value> field = item.get("Names")
|   if !field.ok: return err(1001, "docker: no field Names")
|   if field.value.isNull(): return ok(names)
|   if field.value.kind != json.Kind.Array: return err(1001, "docker: field Names is not an array")
|   for one in field.value.items
|   |   result<string> name = one.asString()
|   |   if !name.ok: return err(1001, "docker: field Names has a value that is not a string")
|   |   push(names, name.value)
|   return ok(names)

// The field message of an error answer, or the status if there is none
[string]messageFrom(i32: status, result<string>: body) @private
|   string plain = "docker: HTTP " + status
|   if !body.ok: return plain
|   result<json.Value> root = json.parse(body.value)
|   if !root.ok: return plain
|   result<string> message = textField(root.value, "message")
|   if !message.ok: return plain
|   return message.value

// ---------- Tests ----------

[string]common(string: daemonMin, string: daemonMax) @private
|   result<ApiVersion> low = parseVersion(daemonMin)
|   result<ApiVersion> high = parseVersion(daemonMax)
|   result<ApiVersion> version = agree(oldest(), newest(), low.value, high.value)
|   if !version.ok: return "" + version.code
|   return version.value.text()

[void]versions_are_pairs_of_numbers() @test
|   assert_eq(common("1.12", "1.43"), "1.43")
|   assert_eq(common("1.40", "1.57"), "1.57")
|   assert_eq(common("1.44", "1.100"), "1.57")
|   assert_eq(common("1.57", "2.0"), "1.57")
|   assert_eq(common("1.58", "1.100"), "1002")
|   assert_eq(common("1.2", "1.9"), "1002")
|   array<string> wrong = ["", "1", "1.", "1.2.3", "1.x", "-1.2", "1.99999999999"]
|   for text in wrong
|   |   assert_eq(parseVersion(text).code, 1001)

[result<void>]names_can_be_absent() @test
|   array<Container> found = containersFrom("[{\"Id\":\"a\",\"Names\":null,\"Image\":\"i\",\"State\":\"dead\"}]")?
|   assert_eq(found[0].name(), "")
|   assert_eq(containersFrom("{}").code, 1001)
|   assert_eq(containersFrom("[1]").code, 1001)
|   assert_eq(containersFrom("[{\"Id\":1}]").code, 1001)
|   return ok()

[void]empty_socket_never_means_tcp() @test
|   Client docker = Client("")
|   assert_eq(docker.ping().code, 1)
