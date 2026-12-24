// ошибка
[struct]E
|   late string name

[i32]f(i32: n)
|   E e = E()
|   if n > 0: e.name = "x"
|   return len(e.name)
[i32]main()
|   return f(0)
