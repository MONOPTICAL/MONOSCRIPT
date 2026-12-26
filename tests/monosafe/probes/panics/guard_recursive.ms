// ошибка
[i32]f(i32: n)
|   if n == 3: panic("three")
|   if n > 10: return 0
|   return f(n + 1)
[i32]main()
|   return f(0)
