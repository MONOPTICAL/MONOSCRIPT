// expect-error: Method 'leave' of struct 'NetSocket' is private in module 'mono.net.socket'
use
|> mono.net.tcp

[void]main()
|   TcpStream s = TcpStream()
|   s.socket.leave()
