// ошибка
[enum]Kind
|   A
|   B
[namespace]q
|   [enum]Kind
|   |   B
|   |   A
|   [i32]f(Kind: k)
|   |   if k == Kind.B: panic("b")
|   |   return k->i32
[i32]main()
|   if Kind.A->i32 != 0: return 0
|   return q.f(0->q.Kind)
