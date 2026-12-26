// ошибка
[struct]B
|   i32 n = 3
[void]dec(B: b)
|   b.n -= 1
[i32]f(B: b)
|   if b.n == 0: return 0
|   i32 s = 0
|   for i in range(5)
|   |   s += 10 / b.n
|   |   dec(b)
|   return s
[i32]main()
|   return f(B())
