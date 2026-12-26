// верно
[i32]f(i32: n)
|   if n < 0 or n >= 32: return 0
|   return 1 shl n
[i32]main()
|   return f(40)
