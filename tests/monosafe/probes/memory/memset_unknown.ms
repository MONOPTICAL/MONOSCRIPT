// ошибка
[extern]c("c")
|   [ptr<void>]memset(ptr<void>: d, i32: v, usize: n)
[i32]main()
|   array<i32> a = [1]
|   unsafe
|   |   c.memset(data(a), 0, 4000)
|   return 1
