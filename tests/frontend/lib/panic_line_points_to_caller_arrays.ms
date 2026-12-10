// expect-runtime-error: index 5 out of bounds (len 1) at line 8
// Ошибка индекса внутри arrays.removeAt: строка вызова, а не строка в arrays.ms
use
|> mono.core.arrays

[i32]main()
|   array<i32> a = [1]
|   arrays.removeAt(a, 5)
|   return 0
