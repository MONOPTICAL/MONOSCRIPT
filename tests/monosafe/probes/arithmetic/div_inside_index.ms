// ошибка
[i32]f(array<i32>: a, i32: n)
|   if len(a) < 100: return 0
|   return a[(10 / n) band 7]
[i32]main()
|   return f(make<i32>(100), 0)
