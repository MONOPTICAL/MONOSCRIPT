// ошибка
[i32]f(array<i32>: a)
|   if len(a) < 2 or a[0] <= 0: return 0
|   array<i32> z = [0]
|   copyInto(a, 0, z)
|   return 10 / a[0]
[i32]main()
|   return f([1, 2])
