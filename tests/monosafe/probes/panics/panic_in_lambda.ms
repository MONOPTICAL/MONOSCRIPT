// ошибка
[i32]main()
|   func<i32, i32> f = [i32](i32: n):
|   |   if n < 0: panic("negative")
|   |   return n
|   return f(-1)
