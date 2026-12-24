// верно
[struct]E
|   late string name

[i32]f(E: e)
|   if defined e.name: return len(e.name)
|   return 0
[i32]main()
|   return f(E())
