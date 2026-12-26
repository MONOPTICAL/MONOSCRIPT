// ошибка
[void]f(array<i32>: a, i32: k)
|   if k > 0: g(a, k - 1)
|   if len(a) == 0: return
|   unsafe
|   |   store(data(a), 0)
[void]g(array<i32>: a, i32: k)
|   if k > 0: f(a, k - 1)
[i32]main()
|   array<i32> a = [1]
|   array<i32> b = [1]
|   if a[0] == 0: return 0
|   f(b, 0)
|   g(a, 1)
|   return 10 / a[0]
