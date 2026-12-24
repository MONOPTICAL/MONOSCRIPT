// ошибка
[struct]B
|   i32 n = 1
[i64]big(i64: a)
|   if a == 5: panic("five")
|   return a
[i64]small(i32: a)
|   return a->i64
[i32]main()
|   map<string, func<i64, i64>> t = {"b": big}
|   map<string, func<i32, i64>> u = {"s": small}
|   i32 k = 5
|   i64 x = u["s"](k)
|   return t["b"](k)->i32
