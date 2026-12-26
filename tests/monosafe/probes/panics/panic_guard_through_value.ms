// ошибка
[i32]f(i32: n)
|   if n < 0: panic("negative")
|   return n
[i32]call(func<i32, i32>: g)
|   return g(-1)
[i32]main()
|   return call(f)
