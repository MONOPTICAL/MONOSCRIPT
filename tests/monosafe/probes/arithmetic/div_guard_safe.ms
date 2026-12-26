// верно
[i32]f(i32: a, i32: b)
|   if b <= 0: return 0
|   return a / b + a % b
[i32]main()
|   return f(0, 3)
