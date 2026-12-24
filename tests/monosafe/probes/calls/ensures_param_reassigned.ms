// ошибка
[i32]f(i32: n)
|   ensures n > 0
|   n = 5
|   return n
[i32]main()
|   i32 k = 0
|   i32 r = f(k)
|   return r / k
