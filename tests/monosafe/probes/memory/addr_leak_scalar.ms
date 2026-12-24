// ошибка
[i32]main()
|   array<i32> a = [1]
|   i32 i = 0
|   unsafe
|   |   ptr<i32> p = addr(i)
|   |   i = 0
|   |   store(p, 7)
|   return a[i]
