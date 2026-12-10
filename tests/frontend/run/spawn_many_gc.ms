// expect-output: 400000
// Много задач одновременно выделяют память, сборщик мусора работает посреди них
[array<i64>]build(i64: n)
|   array<i64> a = []
|   for i in range(n)
|   |   array<i64> junk = [i, i, i]
|   |   push(a, i + len(junk))
|   return a

[i32]main()
|   array<task<array<i64>>> tasks = []
|   for i in range(100)
|   |   push(tasks, spawn([array<i64>]() -> build(4000)))
|   i64 total = 0
|   array<i64> empty = []
|   for t in tasks
|   |   total = total + len(wait(t)? else empty)
|   echo(cstr(total))
|   return 0
