// ошибка
[enum]C
|   Red
|   Green
[i32]f(C: c, i32: n)
|   match c
|   |   C.Red: return 1
|   |   C.Green: return 10 / n
[i32]main()
|   return f(C.Green, 0)
