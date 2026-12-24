// ошибка
[extern]c("c")
|   [ptr<i32>]malloc(usize: n)
|   [void]free(ptr<void>: p)
[i32]f(i32: x)
|   unsafe
|   |   ptr<i32> p = c.malloc(4)
|   |   if ptrNull(p): return 0
|   |   if x > 0: c.free(p)
|   |   store(p, 1)
|   return 1
[i32]main()
|   return f(1)
