// ошибка
[struct]Z
|   i32 k = 0
|   [void]zero(array<i32>: a)
|   |   if len(a) == 0: return
|   |   unsafe
|   |   |   store(data(a), self.k)
[i32]main()
|   Z z = Z()
|   array<i32> a = [1]
|   if a[0] == 0: return 0
|   z.zero(a)
|   return 10 / a[0]
