// ошибка
[array<i32>]f(array<i32>: a)
|   ensures len(result) == len(a)
|   array<i32> r = []
|   for x in a
|   |   if x > 1: push(r, x)
|   return r
[i32]main()
|   array<i32> a = [1, 2, 3]
|   array<i32> out = []
|   return len(f(a))
