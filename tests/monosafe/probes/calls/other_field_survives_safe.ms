// верно
[struct]B
|   i32 n = 1
|   i32 hits = 0
|   [void]hit()
|   |   self.hits += 1
[i32]f(B: b)
|   if b.n == 0: return 0
|   b.hit()
|   return 10 / b.n
[i32]main()
|   return f(B())
