// ошибка
[struct]B
|   i32 n = 1
[struct]Eater
|   i32 k = 0
|   [void]init(B: b)
|   |   b.n = 0
[i32]f(B: b)
|   if b.n == 0: return 0
|   Eater e = Eater(b)
|   return 10 / b.n
[i32]main()
|   return f(B())
