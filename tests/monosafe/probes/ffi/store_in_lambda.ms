// ошибка
[void]zero(array<i32>: a)
|   if len(a) == 0: return
|   unsafe
|   |   store(data(a), 0)

[void]call(func: g() -> void)
|   g()
[i32]main()
|   array<i32> a = [1]
|   if a[0] == 0: return 0
|   call([void]() -> zero(a))
|   return 10 / a[0]
