// ошибка
use mono.core.parse
[i32]main()
|   array<i32> a = [1]
|   i32 i = 0
|   attempt
|   |   i = 5
|   |   i32 v = parse.int32("x")?
|   |   i = 0
|   else e
|   |   return a[i]
|   return 0
