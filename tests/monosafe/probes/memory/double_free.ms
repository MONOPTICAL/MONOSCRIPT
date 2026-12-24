// ошибка
[extern]c("c")
|   [ptr<void>]malloc(usize: n)
|   [void]free(ptr<void>: p)
[i32]main()
|   unsafe
|   |   ptr<void> p = c.malloc(4)
|   |   c.free(p)
|   |   c.free(p)
|   return 1
