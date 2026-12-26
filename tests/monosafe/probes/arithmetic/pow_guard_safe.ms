// верно
[i32]f(i32: n)
|   if n < 0: return 0
|   return 2 ** n
[i32]main()
|   return f(0) - 1
