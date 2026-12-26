// ошибка
[void]put(map<i32, i32>: m, i32: k)
|   m[k + 10] = 1
[i32]main()
|   map<i32, i32> m = {1: 1}
|   for k in m
|   |   put(m, k)
|   return 0
