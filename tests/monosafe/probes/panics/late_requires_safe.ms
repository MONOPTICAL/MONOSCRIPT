// верно
[struct]E
|   late string name

[i32]f(E: e)
|   requires defined e.name
|   return len(e.name)
[i32]main()
|   E e = E()
|   e.name = ""
|   return f(e)
