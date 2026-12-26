// ошибка
[void]f(array<i32>: a)
|   if len(a) == 0: return
|   unsafe
|   |   store(data(a), 0)
[i32]main()
|   array<i32> a = [1]
|   i32 s = 0
|   if a[0] == 0: return 0
|   for i in range(2)
|   |   s += 10 / a[0]
|   |   f(a)
|   return s
