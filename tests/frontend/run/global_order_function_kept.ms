// expect-output: 5
[struct]Server
|   func<i32> h = [i32]() -> 0
|   [void]init(func: g() -> i32)
|   |   self.h = g
Server s = Server(f)
i32 a = 5
[i32]f()
|   return a
[i32]main()
|   echo(cstr(s.h()))
|   return 0
