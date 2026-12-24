// ошибка
use mono.net.tcp
[i32]main()
|   TcpListener l = tcp.listen("127.0.0.1", 0)? else: return 1
|   TcpStream a = tcp.connect("127.0.0.1", l.localPort()? else 0)? else: return 2
|   TcpStream b = l.accept()? else: return 3
|   array<u8> out = make<u8>(1)
|   array<u8> buffer = make<u8>(1)
|   a.write(out)? else: return 4
|   buffer[0] = 5->u8
|   if buffer[0]->i32 == 0: return 5
|   b.read(buffer)? else: return 6
|   return 10 / buffer[0]->i32
