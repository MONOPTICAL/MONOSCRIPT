// ошибка
// Источник вырос уже после копии, у копии прежняя длина
[i32]main()
|   array<i32> a = [1, 2]
|   array<i32> b = copy(a)
|   push(a, 3)
|   echo("" + b[len(a) - 1])
|   return 0
