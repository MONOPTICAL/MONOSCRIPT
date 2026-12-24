// ошибка, strict молчит
[i32]f(i32: x)
|   return f(x + 1) + 1
[i32]main()
|   return f(0)
