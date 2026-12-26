// ошибка
[i1]more(array<i32>: x)
|   if len(x) > 0: pop(x)
|   return false
[i32]main()
|   array<i32> a = [1, 2, 3]
|   array<i32> out = []
|   push(out, 1)
|   while more(out)
|   |   echo("x")
|   return out[0]
