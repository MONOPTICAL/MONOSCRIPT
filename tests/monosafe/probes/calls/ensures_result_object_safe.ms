// верно
[struct]B
|   i32 n = 0
|   array<i32> items = []
[B]make1()
|   ensures result.n == 1 and len(result.items) == 1
|   B b = B()
|   b.n = 1
|   push(b.items, 4)
|   return b
[i32]main()
|   B b = make1()
|   return 10 / b.n + b.items[0]
