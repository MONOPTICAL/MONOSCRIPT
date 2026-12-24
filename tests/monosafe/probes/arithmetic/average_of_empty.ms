// ошибка
[i32]avg(array<i32>: a)
|   i32 s = 0
|   for x in a
|   |   s += x
|   return s / len(a)
[i32]main()
|   return avg([])
