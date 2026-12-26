// ошибка
[extern]c("c")
|   [ptr<i32>]malloc(usize: n)
|   [void]free(ptr<void>: p)
[void]drop(ptr<i32>: p)
|   unsafe
|   |   c.free(p)
[i32]main()
|   unsafe
|   |   ptr<i32> p = c.malloc(4)
|   |   if ptrNull(p): return 0
|   |   drop(p)
|   |   store(p, 1)
|   return 1
