// верно
[i32]main()
|   map<i32, i32> m = {1: 1, 2: 2}
|   for k in m
|   |   if k == 1
|   |   |   del(m, k)
|   |   |   break
|   return 0
