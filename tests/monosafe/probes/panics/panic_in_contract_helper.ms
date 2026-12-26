// ошибка
[i1]good(i32: n) @pure
|   if n < 0: panic("neg")
|   return true
[i32]f(i32: n)
|   requires good(n)
|   return n
[i32]main()
|   return f(-1)
