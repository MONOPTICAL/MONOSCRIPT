// ошибка
[i32]pos(i32: n)
|   ensures n > 0
|   if n <= 0: panic("not positive")
|   return n
[i32]f(i32: a, i32: b)
|   if a == 1 or pos(b) == 100: return 10 / b
|   return 0
[i32]main()
|   return f(1, 0)
