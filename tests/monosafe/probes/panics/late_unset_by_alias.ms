// ошибка
[struct]E
|   late string name

[i32]f(E: a, E: b)
|   if !defined a.name: return 0
|   unset b.name
|   return len(a.name)
[i32]main()
|   E e = E()
|   e.name = "x"
|   return f(e, e)
