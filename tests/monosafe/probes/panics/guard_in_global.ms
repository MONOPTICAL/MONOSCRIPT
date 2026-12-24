// ошибка
[i32]bad(i32: n)
|   if n < 0: panic("neg")
|   return n
i32 g = bad(-1)
[i32]main()
|   return g
