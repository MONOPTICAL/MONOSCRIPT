// ошибка
[void]put(array<array<i32>>: all, array<i32>: x)
|   push(all, x)
[i32]main()
|   array<i32> a = [1]
|   array<array<i32>> all = []
|   put(all, a)
|   pop(all[0])
|   return a[0]
