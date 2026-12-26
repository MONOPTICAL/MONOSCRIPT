// ID, name, image and state of every container of a local Docker Engine:
// ms run examples/containers.ms
// The daemon is the one in DOCKER_HOST or /var/run/docker.sock. An argument is the path of another socket
use
|> mono.core.os
|> monodocker
|> env

[result<void>]show(string: socket)
|   Client docker = fromEnv(socket)?
|   docker.ping()?
|   Version version = docker.version()?
|   echo("Docker Engine " + version.engine + ", API " + docker.apiVersion()?)
|   array<Container> containers = docker.containers(true)?
|   for c in containers
|   |   echo(c.id + " " + c.name() + " " + c.image + " " + c.state)
|   return ok()

[i32]main()
|   array<string> args = os.args()
|   if len(args) > 1
|   |   eecho("usage: ms run examples/containers.ms [SOCKET]")
|   |   return 2
|   string socket = ""
|   if len(args) == 1: socket = args[0]
|   show(socket)? else: eecho("" + error.code + " " + error.error); return 1
|   return 0
