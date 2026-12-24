// ошибка
[array<i32>]id(array<i32>: a)
|   return a
[i32]main()
|   array<i32> a = [1]
|   array<i32> b = a |> id
|   if len(b) != 1: return 0
|   pop(a)
|   return b[0]
