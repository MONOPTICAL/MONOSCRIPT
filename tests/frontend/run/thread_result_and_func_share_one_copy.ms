// expect-output: 22
// expect-output: 1
[void]main()
|   array<i32> a = [1]
|   result<array<i32>> r = ok(a)
|   func<i32> f = [i32]():
|   |   push(a, 2)
|   |   return len(a)
|   task<i32> t = spawn([i32]():
|   |   f()
|   |   return len(r.value) * 10 + len(a)
|   )
|   echo(cstr(wait(t).value))
|   echo(cstr(len(a)))
