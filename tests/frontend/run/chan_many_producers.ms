// expect-output: 4000 7998000
// Четыре потока пишут в один маленький канал, main читает всё: ничего не теряется и не дублируется
[void]produce(chan<i64>: out, i64: from)
|   for i in range(from, from + 1000)
|   |   send(out, i)

// Закрывает канал, когда все производители закончили: тогда for в main завершится
[void]closeWhenDone(array<task<void>>: producers, chan<i64>: out)
|   for t in producers
|   |   _ ^= wait(t)
|   close(out)

[i32]main()
|   chan<i64> values = chan(2)
|   array<task<void>> producers = []
|   for p in range(4)
|   |   i64 from = p * 1000
|   |   push(producers, spawn([void]() -> produce(values, from)))
|   closer ^= spawn([void]() -> closeWhenDone(producers, values))
|   i64 count = 0
|   i64 total = 0
|   for v in values
|   |   count = count + 1
|   |   total = total + v
|   echo(cstr(count) + " " + cstr(total))
|   _ ^= wait(closer)
|   return 0
