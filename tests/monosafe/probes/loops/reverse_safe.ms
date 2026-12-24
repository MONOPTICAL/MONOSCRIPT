// верно
[void]rev(array<i32>: a)
|   i32 n = len(a)
|   for i in range(n / 2)
|   |   i32 t = a[i]
|   |   a[i] = a[n - 1 - i]
|   |   a[n - 1 - i] = t
[i32]main()
|   rev([1, 2, 3])
|   return 0
