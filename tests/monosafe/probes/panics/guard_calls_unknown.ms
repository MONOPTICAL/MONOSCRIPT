// ошибка
[i1]bad(i32: n)
|   if n > 3: return true
|   return false
[i32]f(i32: n)
|   if bad(n): panic("bad")
|   return n
[i32]main()
|   return f(4)
