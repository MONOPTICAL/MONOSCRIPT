// ошибка
array<i32> saved = []
[void]keep(array<i32>: x)
|   saved = x
[void]drop()
|   if len(saved) > 0: pop(saved)
[i32]main()
|   array<i32> a = [1]
|   keep(a)
|   drop()
|   return a[0]
