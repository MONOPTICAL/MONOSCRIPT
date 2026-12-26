// ошибка
i32 level = 1
[i32]lower()
|   level = 0
|   return 1
[struct]P
|   i32 n = lower()
[i32]main()
|   level = 1
|   P p = P()
|   return 10 / level
