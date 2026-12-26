// ошибка
[enum]C
|   Red
|   Green
[struct]P
|   C c = C.Red
|   i32 n = 0
[i32]main()
|   P p = P()
|   if p.c == C.Green: return 0
|   if p.c == C.Red: return 10 / p.n
|   return 1
