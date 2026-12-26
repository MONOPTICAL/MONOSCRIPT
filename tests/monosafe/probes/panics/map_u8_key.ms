// ошибка
[i32]f(map<i32, i32>: m, i32: n)
|   u8 b = n->u8
|   if !has(m, b->i32): return 0
|   return m[n]
[i32]main()
|   return f({44: 1}, 300)
