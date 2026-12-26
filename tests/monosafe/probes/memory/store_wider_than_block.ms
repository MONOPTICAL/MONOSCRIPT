// ошибка
[extern]c("c")
|   [ptr<i64>]malloc(usize: n)
|   [void]free(ptr<void>: p)
[i32]main()
|   unsafe
|   |   ptr<i64> p = c.malloc(4)
|   |   if ptrNull(p): return 0
|   |   store(p, 1)
|   |   c.free(p)
|   return 1
