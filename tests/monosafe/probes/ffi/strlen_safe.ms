// верно
[extern]c("c")
|   [usize]strlen(cstr: text)
[usize]size(string: text)
|   unsafe
|   |   return c.strlen(text)
[i32]main()
|   echo("" + size("hello"))
|   return 0
