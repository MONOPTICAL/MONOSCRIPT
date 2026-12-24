// ошибка
[i32]main()
|   map<i32, i32> m = {1: 1, 2: 2}
|   for k in m
|   |   del(m, k)
|   return 0
