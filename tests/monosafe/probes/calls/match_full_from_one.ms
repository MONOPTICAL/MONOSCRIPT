// верно
[enum]C
|   Red = 1
|   Green
[i32]f(C: c)
|   match c
|   |   C.Red: return 1
|   |   C.Green: return 2
[i32]main()
|   return f(C.Red)
