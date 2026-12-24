// ошибка
[struct]B
|   map<i32, i32> m = {1: 1, 2: 2}
[i32]f(B: a, B: b)
|   for k in a.m
|   |   if has(b.m, 2): del(b.m, 2)
|   return 0
[i32]main()
|   B b = B()
|   return f(b, b)
