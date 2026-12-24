// ошибка
[struct]B
|   array<i32> items = []
[void]f(array<i32>: a, B: b)
|   ensures len(a) == 1
|   b.items = []
|   if len(a) == 0: push(a, 1)
[i32]main()
|   B b = B()
|   f(b.items, b)
|   return b.items[0]
