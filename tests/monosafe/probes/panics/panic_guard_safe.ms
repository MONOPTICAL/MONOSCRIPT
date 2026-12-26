// верно
[i32]f(i32: n)
|   if n < 0: panic("negative")
|   if n > 100: panic("too big")
|   return n
[i32]g(i32: n)
|   if n < 0 or n > 10: return 0
|   return f(n * 2)
[i32]main()
|   return g(0)
