// expect-error: 2: add a return at the end
[i32]f(i32: x)
|   if x > 0
|   |   return 1

[i32]main()
|   return f(1)
