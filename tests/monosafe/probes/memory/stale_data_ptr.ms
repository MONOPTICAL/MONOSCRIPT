// ошибка
[i32]main()
|   array<i32> a = [1]
|   unsafe
|   |   ptr<i32> p = data(a)
|   |   for i in range(100)
|   |   |   push(a, i)
|   |   store(p, 9)
|   return a[0]
