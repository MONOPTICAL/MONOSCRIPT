// ошибка
[struct]C
|   i32 n = 1
[void]check(C: c)
|   if c.n == 0: panic("zero")
[i32]f(C: c)
|   c.n = 0
|   check(c)
|   return 1
[i32]main()
|   return f(C())
