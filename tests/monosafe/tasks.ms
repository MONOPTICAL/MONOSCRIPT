// Задача и канал получают копии, поэтому проверка длины переживает spawn, send и recv
[i32]grow(array<i32>: a)
|   if len(a) < 2147483647: push(a, 9)
|   return len(a)

[i32]main()
|   array<i32> a = [1, 2]
|   array<task<i32>> crew = []
|   chan<array<i32>> line = chan(1)
|   for w in range(2)
|   |   if len(crew) < 2147483647: push(crew, spawn([i32]() -> grow(a)))
|   if len(a) != 2: return 1
|   send(line, a)
|   array<i32> copy = recv(line)
|   for t in crew
|   |   _ ^= wait(t)
|   return a[1] - 2
