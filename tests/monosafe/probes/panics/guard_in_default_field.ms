// ошибка
[i32]bad(i32: n)
|   if n < 0: panic("neg")
|   return n
[struct]P
|   i32 v = bad(-1)
[i32]main()
|   P p = P()
|   return p.v
