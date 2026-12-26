// ошибка
[enum]C
|   Red
|   Green
[T]convert<T>(i32: n, T: like)
|   return n->T
[i32]main()
|   match convert(7, C.Red)
|   |   C.Red: return 1
|   |   C.Green: return 2
