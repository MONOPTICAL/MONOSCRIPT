// ошибка
[array<i32>]same(array<i32>: x)
|   return x
[i32]main()
|   array<i32> a = [1]
|   array<i32> b = same(a)
|   pop(b)
|   return a[0]
