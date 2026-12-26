// ошибка
[enum]C
|   Red
|   Green
[i32]f(C: c)
|   match c
|   |   C.Red: return 1
|   |   C.Green: return 2
[i32]main()
|   return f(7->C)
