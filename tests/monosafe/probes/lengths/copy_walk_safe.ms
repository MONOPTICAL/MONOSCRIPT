// верно
[i32]f(array<i32>: a)
|   array<i32> out = []
|   for x in a
|   |   push(out, x)
|   if len(a) == 0: return 0
|   return out[len(a) - 1] - 3
[i32]main()
|   return f([1, 2, 3])
