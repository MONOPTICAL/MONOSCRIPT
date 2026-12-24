// ошибка
[i32]main()
|   map<i32, i32> m = {1: 1, 2: 2}
|   for k in m
|   |   for j in m
|   |   |   if j == 2
|   |   |   |   del(m, j)
|   |   |   |   break
|   return 0
