// ошибка
[struct]T
|   i32 n = 0
|   [void]init(array<i32>: a)
|   |   if len(a) > 0: pop(a)
[i32]g(i32: n, T: t)
|   requires n == 0
|   return n
[i32]main()
|   array<i32> a = [1]
|   return g(len(a) - 1, T(a)) + a[0]
