// ошибка, strict молчит
[extern]c("c")
|   [ptr<i32>]malloc(usize: n)
|   [void]free(ptr<void>: p)
[i32]main()
|   unsafe
|   |   ptr<i32> p = c.malloc(4)
|   |   if ptrNull(p): return 0
|   |   echo(cstr(load(p)))
|   |   c.free(p)
|   return 1
