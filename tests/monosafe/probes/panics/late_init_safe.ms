// верно
[struct]E
|   late string name
|   [void]init(string: s)
|   |   self.name = s
[i32]main()
|   E e = E("")
|   return len(e.name)
