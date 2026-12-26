// верно
[i32]f(i32: x, i32: n)
|   return x shr (n band 31)
[i32]main()
|   return f(0, 40)
