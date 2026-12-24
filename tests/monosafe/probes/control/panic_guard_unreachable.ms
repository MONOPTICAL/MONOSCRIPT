// верно
[i32]f(i32: x)
|   requires x > 0
|   if x <= 0: panic("no")
|   return x
[i32]main()
|   return f(1) - 1
