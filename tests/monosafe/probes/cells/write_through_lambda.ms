// ошибка
[void]zero(array<i32>: b)
|   b[0] = 0
[void]call(func: g() -> void)
|   g()
[i32]f(array<i32>: a)
|   if len(a) < 2 or a[0] <= 0: return 0
|   call([void]() -> zero(a))
|   return 10 / a[0]
[i32]main()
|   return f([1, 2])
