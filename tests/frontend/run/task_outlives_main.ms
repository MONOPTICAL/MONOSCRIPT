// expect-output: done
// main закончилась, а задачи ещё считают: раньше JIT освобождал их код, и процесс падал
[i32]spin(chan<i32>: started)
|   send(started, 1)
|   i32 n = 1
|   while n != 0
|   |   n = n * 3
|   return n
[i32]main()
|   chan<i32> started = chan(8)
|   for i in range(6)
|   |   _ ^= spawn([i32]() -> spin(started))
|   for i in range(6)
|   |   _ ^= recv(started)
|   echo("done")
|   return 0
