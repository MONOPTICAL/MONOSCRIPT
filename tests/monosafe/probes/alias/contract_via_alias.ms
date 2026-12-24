// ошибка
[i32]top(array<i32>: a)
|   requires len(a) > 0
|   return a[0]
[array<i32>]same(array<i32>: a)
|   return a
[i32]main()
|   array<i32> a = [1]
|   array<i32> b = same(a)
|   if len(b) == 0: return 0
|   pop(a)
|   return top(b)
