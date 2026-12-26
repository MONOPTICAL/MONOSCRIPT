// ошибка
[struct]E
|   late string name

[void]clear(E: e)
|   unset e.name
[i32]main()
|   E e = E()
|   e.name = "x"
|   clear(e)
|   return len(e.name)
