// ошибка
[void]f(ptr<i32>: p)
|   unsafe
|   |   store(ptrAdd(p, 9), 1)
[i32]main()
|   array<i32> a = [1]
|   unsafe
|   |   f(data(a))
|   return 1
