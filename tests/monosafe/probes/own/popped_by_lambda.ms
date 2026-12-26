// ошибка
[void]drop(array<i32>: x)
|   if len(x) > 0: pop(x)
[void]call(func: g() -> void)
|   g()
[i32]main()
|   array<i32> a = [1]
|   call([void]() -> drop(a))
|   return a[0]
