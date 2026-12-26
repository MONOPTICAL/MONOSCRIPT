// expect-error: Global variable 'a' is used before it is created
[struct]Server
|   func<i32> h = [i32]() -> 0
|   [void]init(func: g() -> i32)
|   |   self.h = g
|   [i32]run()
|   |   return self.h()
Server s = Server(f)
i32 z = s.run()
array<i32> a = [1, 2]
[i32]f()
|   return a[1]
[i32]main()
|   return z
