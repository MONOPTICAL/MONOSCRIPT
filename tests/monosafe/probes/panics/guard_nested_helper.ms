// ошибка
[void]need(i1: c)
|   if !c: panic("need")
[void]positive(i32: n)
|   need(n > 0)
[i32]f(i32: n)
|   positive(n)
|   return 10 / n
[i32]g(i32: n)
|   i32 k = n - 1
|   return f(k)
[i32]main()
|   return g(1)
