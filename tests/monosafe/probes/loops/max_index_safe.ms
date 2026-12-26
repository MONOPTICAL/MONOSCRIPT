// верно
[i32]best(array<i32>: a)
|   requires len(a) > 0
|   i32 b = 0
|   for i in range(len(a))
|   |   if a[i] > a[b]: b = i
|   return b
[i32]main()
|   return best([3, 1, 2])
