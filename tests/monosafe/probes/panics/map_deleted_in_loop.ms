// ошибка
[i32]main()
|   map<i32, i32> m = {0: 1, 1: 1}
|   i32 s = 0
|   if !has(m, 0): return 0
|   for i in range(3)
|   |   s += m[0]
|   |   if i == 1: del(m, 0)
|   return s
