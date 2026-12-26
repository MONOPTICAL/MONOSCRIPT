// The daemon that the environment points to. A module of its own: a program that gives the path itself
// imports only monodocker and does not have to allow env.read
use
|> mono.core.option
|> mono.core.os
|> mono.core.strings
|> mono.tests
|> monodocker

// A client of the daemon at this path. For an empty path the socket comes from DOCKER_HOST, and if that is not set
// or empty, it is /var/run/docker.sock. Error 1003: DOCKER_HOST is not unix:// with an absolute path. Connects nothing yet
[result<Client>]fromEnv(string: path)
|   if path != "": return ok(Client(path))
|   result<Option<string>> host = os.env("DOCKER_HOST")
|   if !host.ok: return err(1003, "docker: cannot read DOCKER_HOST: " + host.error)
|   return ok(Client(socketOf(host.value.unwrapOr(""))?))

// Another scheme is an error: the default socket could belong to another daemon than the one that was meant
[result<string>]socketOf(string: host) @private
|   if host == "": return ok("/var/run/docker.sock")
|   // One slash belongs to the path. The value is not repeated in the message: it can contain a password
|   if !strings.startsWith(host, "unix:///") or len(host) == 8: return err(1003, "docker: DOCKER_HOST must be unix:// with an absolute path")
|   return ok(strings.substr(host, 7, len(host) - 7))

[result<void>]only_absolute_unix_sockets() @test
|   assert_eq(socketOf("")?, "/var/run/docker.sock")
|   assert_eq(socketOf("unix:///run/user/1000/docker.sock")?, "/run/user/1000/docker.sock")
|   array<string> wrong = ["unix://", "unix:///", "unix://docker.sock", "/run/docker.sock", "tcp://127.0.0.1:2375", "ssh://a@b", "npipe:////./pipe/docker", "UNIX:///x", " unix:///x"]
|   for host in wrong
|   |   assert_eq(socketOf(host).code, 1003)
|   return ok()
