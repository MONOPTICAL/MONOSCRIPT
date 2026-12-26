// ошибка
[result<array<i32>>]wrap(array<i32>: a)
|   return ok(a)
[i32]main()
|   array<i32> a = [1]
|   array<i32> b = wrap(a)? else []
|   if len(b) != 1: return 0
|   pop(a)
|   return b[0]
