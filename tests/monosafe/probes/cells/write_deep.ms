// ошибка
[void]zero(array<i32>: b)
|   b[0] = 0
[void]outer(array<i32>: b)
|   zero(b)
[i32]f(array<i32>: a)
|   if len(a) < 2 or a[0] <= 0: return 0
|   outer(a)
|   return 10 / a[0]
[i32]main()
|   return f([1, 2])
