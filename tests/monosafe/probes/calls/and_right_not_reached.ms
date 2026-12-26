// ошибка
[i32]pos(i32: n)
|   ensures n > 0
|   if n <= 0: panic("not positive")
|   return n
[i32]f(i32: a, i32: b)
|   if a == 1 and pos(b) == 100: return 1
|   return 10 / b
[i32]main()
|   return f(0, 0)
