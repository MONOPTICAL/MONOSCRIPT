// ошибка
[i32]f(i32: n)
|   if n >= 32: return 0
|   return 1 shr n
[i32]main()
|   return f(-1)
