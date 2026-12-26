// ошибка
[i32]f(i32: n)
|   if n < 0: panic("negative")
|   return n
[i32]main()
|   return f(-1)
