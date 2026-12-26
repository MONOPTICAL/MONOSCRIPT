// ошибка
[extern]c("c")
|   [ptr<void>]memcpy(ptr<void>: d, ptr<void>: s, usize: n)
[i32]main()
|   array<i32> a = [1]
|   array<i32> b = [1, 2, 3, 4, 5, 6, 7, 8]
|   unsafe
|   |   c.memcpy(data(a), data(b), 32)
|   return 1
