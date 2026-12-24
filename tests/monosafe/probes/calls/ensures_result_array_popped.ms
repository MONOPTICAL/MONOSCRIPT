// ошибка
[array<i32>]two()
|   ensures len(result) == 2
|   return [1, 2]
[i32]main()
|   array<i32> a = two()
|   array<i32> b = a
|   pop(b)
|   return a[1]
