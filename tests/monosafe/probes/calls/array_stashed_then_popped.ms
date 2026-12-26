// ошибка
[struct]B
|   array<i32> items = []
[void]keep(B: b, array<i32>: a)
|   ensures len(b.items) == len(a)
|   b.items = a
[i32]main()
|   array<i32> a = [1]
|   B b = B()
|   keep(b, a)
|   pop(b.items)
|   return a[0]
