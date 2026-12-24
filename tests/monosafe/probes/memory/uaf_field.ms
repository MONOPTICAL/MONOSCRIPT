// ошибка
[extern]c("c")
|   [ptr<i32>]malloc(usize: n)
|   [void]free(ptr<void>: p)
[struct]H @repr(C)
|   ptr<i32> p
[i32]main()
|   unsafe
|   |   H h = H()
|   |   h.p = c.malloc(4)
|   |   if ptrNull(h.p): return 0
|   |   c.free(h.p)
|   |   store(h.p, 1)
|   return 1
