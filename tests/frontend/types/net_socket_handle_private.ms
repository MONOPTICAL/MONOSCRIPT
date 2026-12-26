// expect-error: Field 'handle' of struct 'NetSocket' is private in module 'mono.net.socket'
use
|> mono.net.tcp

[void]main()
|   TcpStream s = TcpStream()
|   unsafe
|   |   s.socket.handle = null
