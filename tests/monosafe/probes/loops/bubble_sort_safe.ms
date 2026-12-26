// верно
[void]sort(array<i32>: a)
|   for i in range(len(a))
|   |   for j in range(len(a) - 1 - i)
|   |   |   if a[j] > a[j + 1]
|   |   |   |   i32 t = a[j]
|   |   |   |   a[j] = a[j + 1]
|   |   |   |   a[j + 1] = t
[i32]main()
|   sort([3, 1, 2])
|   return 0
