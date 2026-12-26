// ошибка
[struct]B
|   array<i32> items = [1, 2]
[void]drop(B: b)
|   if len(b.items) > 0: pop(b.items)
[i32]f(B: b)
|   if len(b.items) < 2: return 0
|   i32 s = 0
|   for i in range(3)
|   |   s += b.items[1]
|   |   drop(b)
|   return s
[i32]main()
|   return f(B())
