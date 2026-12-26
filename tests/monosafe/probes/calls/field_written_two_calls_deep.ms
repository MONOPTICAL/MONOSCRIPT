// ошибка
[struct]B
|   i32 n = 1
[void]deep(B: x)
|   x.n = 0
[void]middle(B: x)
|   deep(x)
[i32]f(B: b)
|   if b.n == 0: return 0
|   middle(b)
|   return 10 / b.n
[i32]main()
|   return f(B())
