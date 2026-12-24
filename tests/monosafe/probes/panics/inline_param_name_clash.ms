// ошибка
[i32]pick(i32: n, i32: m)
|   return m
[i32]f(i32: m, i32: n)
|   if m == 0: return 0
|   return 10 / pick(m, n)
[i32]main()
|   return f(1, 0)
