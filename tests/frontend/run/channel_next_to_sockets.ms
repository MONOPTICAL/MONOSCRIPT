// expect-output: got 7, closed, 1
// recv, send и close каналов не должны становиться одноимёнными функциями C, которые объявляет mono.net.socket
use mono.net.tcp

[i32]main()
|   chan<i32> numbers = chan(4)
|   send(numbers, 7)
|   string text = "got " + recv(numbers)
|   close(numbers)
|   attempt
|   |   echo("" + recv(numbers))
|   panic info
|   |   text += ", closed"
|   TcpListener server = tcp.listen("127.0.0.1", 0)? else: return 1
|   text += ", " + server.close().ok->i32
|   echo(text)
|   return 0
