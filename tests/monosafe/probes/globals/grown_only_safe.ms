// верно
array<i32> g = [1, 0]
[void]add(i32: x)
|   if len(g) < 100: push(g, x)
[i32]main()
|   add(5)
|   return g[1]
