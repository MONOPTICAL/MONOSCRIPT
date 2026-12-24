// ошибка
[i32]main()
|   array<i32> a = [1]
|   result<array<i32>> r = ok(a)
|   array<i32> b = r.value
|   if len(b) != 1: return 0
|   pop(a)
|   return b[0]
