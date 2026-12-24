// ошибка
[struct]Q
|   i32 n = 1
|   [Q]op_add(array<i32>: x)
|   |   if len(x) > 0: pop(x)
|   |   return self
[i32]main()
|   array<i32> a = [1]
|   Q q = Q()
|   Q w = q + a
|   return a[0]
