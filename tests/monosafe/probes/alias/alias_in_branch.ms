// ошибка
[i32]f(i32: n)
|   array<i32> a = [1]
|   array<i32> b = [2]
|   if n > 0: b = a
|   if len(b) != 1: return 0
|   pop(a)
|   return b[0]
[i32]main()
|   return f(1)
