// ошибка
[extern]c("c")
|   [void]qsort(ptr<void>: b, usize: n, usize: s, ptr<void>: f)
[i32]cmp(ptr<i32>: a, ptr<i32>: b)
|   return 0
[i32]main()
|   array<i32> a = [1]
|   unsafe
|   |   c.qsort(data(a), 900, 4, callback(cmp))
|   return 1
