// ошибка
[i32]main()
|   map<i32, i32> m = {1: 1, 2: 2}
|   map<i32, i32> old = m
|   for k in m
|   |   m = {}
|   |   if has(old, 2): del(old, 2)
|   return 0
