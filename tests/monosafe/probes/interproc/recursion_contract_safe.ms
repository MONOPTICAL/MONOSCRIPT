// верно
[i32]f(i32: n)
|   requires n >= 0
|   if n == 0: return 0
|   return f(n - 1)
[i32]main()
|   return f(3)
