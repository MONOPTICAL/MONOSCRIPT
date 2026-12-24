// expect-output: 2
// expect-output: 0
[void]main()
|   array<i32> log = []
|   func<i32> f = [i32]():
|   |   push(log, 1)
|   |   return len(log)
|   task<i32> a = spawn(f)
|   task<i32> b = spawn(f)
|   echo(cstr(wait(a).value + wait(b).value))
|   echo(cstr(len(log)))
