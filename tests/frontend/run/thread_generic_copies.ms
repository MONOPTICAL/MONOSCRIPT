// expect-output: 12
// expect-output: 5
// expect-output: s
// expect-output: 7
[T]later<T>(T: x)
|   task<T> t = spawn([T]() -> x)
|   return wait(t).value
[void]main()
|   array<i32> a = [1]
|   array<i32> b = later(a)
|   push(b, 2)
|   echo(cstr(len(a) * 10 + len(b)))
|   echo(cstr(later(5)))
|   echo(cstr(later("s")))
|   func<i32> f = later([i32]() -> 7)
|   echo(cstr(f()))
