// ошибка
[struct]P
|   i32 n = 1
[P]make0()
|   P p = P()
|   p.n = 0
|   return p
[i32]main()
|   P p = make0()
|   return 10 / p.n
