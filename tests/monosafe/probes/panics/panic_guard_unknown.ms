// ошибка
[i32]f(i32: n)
|   if n < 0: panic("negative")
|   return n
[i32]g(i32: n)
|   i32 k = n - 1
|   return f(k)
[i32]main()
|   return g(0)
