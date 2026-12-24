// верно
[struct]S
|   i32 n = 1
|   array<i32> xs = [1]

[i32]f(array<S>: all, i32: i)
|   if i < 0 or i >= len(all): return 0
|   if all[i].n <= 0: return 0
|   return 0 / all[i].n
[i32]main()
|   return f([S()], 0)
