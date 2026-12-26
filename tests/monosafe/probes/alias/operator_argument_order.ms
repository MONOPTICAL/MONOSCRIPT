// ошибка
[struct]V
|   i32 x = 0
|   [i32]operator+(i32: i)
|   |   return i
[i1]cut(array<i32>: a)
|   if len(a) > 0: pop(a)
|   return true
[i32]main()
|   array<i32> a = [1]
|   V v = V()
|   i32 r = v + a[0]
|   if cut(a) and v + a[0] == 1: return 1
|   return 0
