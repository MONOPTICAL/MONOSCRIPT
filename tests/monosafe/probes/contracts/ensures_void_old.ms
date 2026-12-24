// ошибка
[void]add(array<i32>: a)
|   requires len(a) < 100
|   ensures len(a) == old(len(a)) + 2
|   push(a, 1)
[i32]main()
|   add([1])
|   return 0
