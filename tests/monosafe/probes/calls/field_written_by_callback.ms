// ошибка
[struct]B
|   i32 n = 1
[void]each(func<void>: f)
|   f()
[i32]f(B: b)
|   if b.n == 0: return 0
|   each([void]():
|   |   b.n = 0
|   )
|   return 10 / b.n
[i32]main()
|   return f(B())
