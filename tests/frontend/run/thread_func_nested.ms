// expect-output: 6
// expect-output: 10
// expect-output: 0
// expect-output: 3
[struct]Node
|   array<i32> items = []
|   func<i32> f = [i32]() -> 0
[void]main()
|   array<i32> log = []
|   func<i32> inner = [i32]():
|   |   push(log, 1)
|   |   return len(log)
|   func<i32> outer = [i32]() -> inner() + inner()
|   array<func<i32>> list = [inner, outer]
|   map<string, func<i32>> table = {"a": outer}
|   result<func<i32>> r = ok(outer)
|   task<i32> a = spawn([i32]() -> list[0]() + list[1]())
|   func<i32> rv = r.value
|   task<i32> b = spawn([i32]() -> table["a"]() + rv())
|   echo(cstr(wait(a).value))
|   echo(cstr(wait(b).value))
|   echo(cstr(len(log)))
|   echo(cstr(outer()))
