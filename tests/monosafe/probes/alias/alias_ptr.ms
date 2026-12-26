// ошибка
[array<i32>]id(array<i32>: a)
|   return a
[i32]main()
|   array<i32> a = [1]
|   array<i32> b = id(a)
|   unsafe
|   |   ptr<i32> p = data(b)
|   |   resize(a, 100000)
|   |   store(p, 1)
|   return 1
