// expect-output: ok
// Предел времени для connect. Очередь слушателя в ядре забита, поэтому новое соединение не отвечает и не отказывает
use
|> mono.tests
|> mono.net.tcp
|> mono.net.socket
|> mono.core.time

[result<void>]run()
|   assert_eq(tcp.connect("127.0.0.1", 1, -1).error, "invalid timeout")
|
|   TcpListener server = tcp.listen("127.0.0.1", 0)?
|   i32 port = server.localPort()?
|   // Отказ приходит сразу, а не по таймауту
|   TcpListener gone = tcp.listen("127.0.0.1", 0)?
|   i32 closed = gone.localPort()?
|   gone.close()?
|   result<TcpStream> refused = tcp.connect("127.0.0.1", closed, 5000)
|   assert_eq(refused.error, "connect failed")
|   assert_eq(sockets.timedOut(refused.code), false)
|
|   // После подключения сокет снова блокирующий: чтение ждёт, а не падает сразу
|   TcpStream client = tcp.connect("127.0.0.1", port, 2000)?
|   TcpStream peer = server.accept()?
|   client.setTimeout(100)?
|   assert_eq(client.readText().error, "timed out")
|   peer.write("late")?
|   assert_eq(client.readText()?, "late")
|
|   array<TcpStream> waiting = []
|   result<TcpStream> last = tcp.connect("127.0.0.1", port, 300)
|   while last.ok and len(waiting) < 1000
|   |   push(waiting, last.value)
|   |   last = tcp.connect("127.0.0.1", port, 300)
|   assert_eq(last.error, "timed out")
|   assert_eq(sockets.timedOut(last.code), true)
|
|   // Сборщик мусора в другом потоке шлёт сигналы. Они не обрывают ожидание и не продлевают его
|   garbage ^= spawn([i32]():
|   |   i32 total = 0
|   |   for i in range(200)
|   |   |   array<i32> a = make<i32>(100000)
|   |   |   gc_collect()
|   |   |   total += len(a)
|   |   |   time.sleepMillis(3)
|   |   return total
|   )
|   time.Instant before = time.monotonic()
|   assert_eq(tcp.connect("127.0.0.1", port, 400).error, "timed out")
|   i64 spent = before.elapsed().millis()
|   assert(spent >= 390 and spent < 3000)
|   wait(garbage)?
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   echo("ok")
|   return 0
