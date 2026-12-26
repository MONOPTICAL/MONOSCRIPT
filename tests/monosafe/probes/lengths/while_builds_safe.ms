// верно
[i32]f(i32: n)
|   array<i32> out = []
|   i32 i = 0
|   while i < n
|   |   push(out, i)
|   |   i += 1
|   if n <= 0: return 0
|   return out[n - 1] - 4
[i32]main()
|   return f(5)
