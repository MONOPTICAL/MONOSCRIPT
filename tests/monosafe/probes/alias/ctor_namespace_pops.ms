// ошибка
[namespace]m
|   [struct]W
|   |   i32 n = 0
|   |   [void]init(array<i32>: a)
|   |   |   if len(a) > 0: pop(a)
|   [i32]f(array<i32>: a)
|   |   if len(a) != 1: return 0
|   |   W w = W(a)
|   |   return a[0]
[i32]main()
|   return m.f([1])
