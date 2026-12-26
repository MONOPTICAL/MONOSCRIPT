// ошибка
[extern]c("c")
|   [ptr<void>]memcpy(ptr<void>: d, ptr<void>: s, usize: n)
[i32]main()
|   i32 x = 1
|   i32 y = 2
|   unsafe
|   |   c.memcpy(addr(x), addr(y), 400)
|   return 1
