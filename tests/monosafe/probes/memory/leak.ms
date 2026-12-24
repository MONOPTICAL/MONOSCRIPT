// ошибка, strict молчит
[extern]c("c")
|   [ptr<i32>]malloc(usize: n)
[i32]main()
|   unsafe
|   |   ptr<i32> p = c.malloc(4)
|   |   if ptrNull(p): return 0
|   |   store(p, 1)
|   return 1
