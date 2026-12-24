// expect-output: 12
[void]main()
|   task<func<i32>> t = spawn([func<i32>]():
|   |   array<i32> log = []
|   |   func<i32> f = [i32]():
|   |   |   push(log, 1)
|   |   |   return len(log)
|   |   return f
|   )
|   func<i32> a = wait(t).value
|   func<i32> b = wait(t).value
|   a()
|   echo(cstr(a() + b() * 10))
