// ошибка
[i32]main()
|   array<i32> a = [1]
|   func<array<i32>> f = [array<i32>]() -> a
|   array<i32> b = f()
|   if len(a) != 1 or len(b) != 1: return 0
|   pop(a)
|   return b[0]
