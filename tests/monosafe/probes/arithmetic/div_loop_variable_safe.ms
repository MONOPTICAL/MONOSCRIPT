// верно
[i32]f(array<i32>: a)
|   i32 s = 0
|   for x in a
|   |   if x > 0: s += 100 / x
|   return s
[i32]main()
|   return f([0])
