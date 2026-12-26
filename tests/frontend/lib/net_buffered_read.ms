// expect-output: ok
// Чтение строк, до разделителя и ровно N байт. Все способы берут данные из одного буфера и ничего не теряют
use
|> mono.tests
|> mono.net.tcp

[result<void>]run()
|   TcpListener server = tcp.listen("127.0.0.1", 0)?
|   TcpStream client = tcp.connect("127.0.0.1", server.localPort()?)?
|   TcpStream peer = server.accept()?
|   peer.setTimeout(100)?
|
|   client.write("GET / HTTP/1.1\r\n\nHost: a\r\nB: c\r\n\r\nbodyпривет")?
|   assert_eq(peer.atEnd()?, false)
|   assert_eq(peer.readLine()?, "GET / HTTP/1.1")
|   assert_eq(peer.readLine()?, "")
|   assert_eq(ms_bytes_to_string(peer.readUntil("\r\n\r\n", 100)?)?, "Host: a\r\nB: c")
|   assert_eq(len(peer.readExact(0)?), 0)
|   array<u8> two = make<u8>(2)
|   assert_eq(peer.read(two)?, 2)
|   assert_eq(two[1]->i32, 111)
|   assert_eq(ms_bytes_to_string(peer.readExact(2)?)?, "dy")
|   assert_eq(peer.readText()?, "привет")
|
|   // Таймаут посреди строки не теряет начало, разделитель может прийти по частям
|   client.write("half\r")?
|   assert_eq(peer.readUntil("\r\n", 100).error, "timed out")
|   assert_eq(peer.readExact(6).error, "timed out")
|   client.write("\nnext\n")?
|   assert_eq(ms_bytes_to_string(peer.readUntil("\r\n", 100)?)?, "half")
|   assert_eq(peer.readLine()?, "next")
|
|   // Предел: ровно limit байт можно, больше нельзя, даже если конца строки ещё нет
|   client.write("12345\n123456")?
|   assert_eq(peer.readLine(5)?, "12345")
|   assert_eq(peer.readLine(5).error, "delimiter not found within limit")
|   assert_eq(peer.readText()?, "123456")
|   assert_eq(peer.readUntil("", 5).ok, false)
|   assert_eq(peer.readExact(-1).ok, false)
|   client.write("\n")?
|   assert_eq(peer.readLine(0)?, "")
|
|   // Больше одного чтения из сокета
|   array<u8> big = make<u8>(300000)
|   for i in range(len(big))
|   |   big[i] = (i % 251)->u8
|   writer ^= spawn([result<void>]() -> client.write(big))
|   peer.setTimeout(5000)?
|   array<u8> got = peer.readExact(300000)?
|   assert(ms_bytes_eq(got, big))
|   wait(writer)??
|
|   client.write("tail")?
|   client.shutdownWrite()?
|   assert_eq(peer.readLine().error, "connection closed")
|   assert_eq(peer.atEnd()?, false)
|   assert_eq(ms_bytes_to_string(peer.readExact(4)?)?, "tail")
|   assert_eq(peer.atEnd()?, true)
|   assert_eq(peer.readText()?, "")
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   echo("ok")
|   return 0
