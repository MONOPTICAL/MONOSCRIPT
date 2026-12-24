// ошибка
[extern]c("c")
|   [ptr<i32>]malloc(usize: n)
|   [void]free(ptr<void>: p)
[i32]main()
|   unsafe
|   |   ptr<i32> p = c.malloc(4)
|   |   if ptrNull(p): return 0
|   |   for i in range(2)
|   |   |   store(p, 1)
|   |   |   c.free(p)
|   return 1
