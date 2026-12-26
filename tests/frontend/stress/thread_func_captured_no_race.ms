// expect-output: 0 0
[void]main()
|   array<i32> log = []
|   func<i32> f = [i32]():
|   |   for i in range(20000)
|   |   |   push(log, i)
|   |   return len(log)
|   array<task<i32>> ts = []
|   for i in range(8)
|   |   push(ts, spawn(f))
|   i32 bad = 0
|   for t in ts
|   |   if wait(t).value != 20000
|   |   |   bad += 1
|   echo(cstr(bad) + " " + cstr(len(log)))
