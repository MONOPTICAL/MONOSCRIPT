// ошибка
[enum]C
|   Red
|   Green
[i32]f(C: c)
|   if c == C.Red: return 1
|   if c == C.Green: return 2
|   return 10 / 0
[i32]main()
|   return f(7->C)
