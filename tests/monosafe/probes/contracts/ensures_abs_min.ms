// ошибка
[i32]abs(i32: x) @pure
|   ensures result >= 0
|   if x < 0: return 0 - x
|   return x
[i32]main()
|   i32 m = -2147483647 - 1
|   return abs(m)
