// ошибка
[struct]B
|   i32 n = 1
|   [B]operator+(B: o)
|   |   o.n = 0
|   |   return self
[i32]f(B: a, B: b)
|   if b.n == 0: return 0
|   B c = a + b
|   return 10 / b.n
[i32]main()
|   return f(B(), B())
