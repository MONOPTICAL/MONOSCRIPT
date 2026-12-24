// ошибка
[i32]f(i32: n)
|   i32 k = n * 2
|   if k > 100: panic("too big")
|   return k
[i32]main()
|   return f(60)
