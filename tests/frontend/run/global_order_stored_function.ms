// expect-output: 2
[struct]Server
|   func<i32> h = [i32]() -> 0
|   [void]init(func: g() -> i32)
|   |   self.h = g
|   [i32]run()
|   |   return self.h()
array<i32> a = [1, 2]
Server s = Server(f)
i32 z = s.run()
i32 later = 1
[i32]f()
|   return a[1]
[i32]main()
|   echo(cstr(z))
|   return 0
