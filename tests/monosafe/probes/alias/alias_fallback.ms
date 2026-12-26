// ошибка
[result<array<i32>>]no()
|   return err("no")
[i32]main()
|   array<i32> a = [1]
|   array<i32> b = no()? else a
|   if len(b) != 1: return 0
|   pop(a)
|   return b[0]
