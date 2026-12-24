// верно
[i32]main()
|   array<i32> a = [1, 2, 3]
|   for x in a
|   |   push(a, x)
|   |   break
|   return a[2] - 3
