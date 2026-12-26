// ошибка
[extern]c("c")
|   [i32]close(i32: fd)
|   [ptr<void>]memcpy(ptr<void>: to, ptr<void>: from, usize: n)

[void]f(array<i32>: a, array<i32>: b)
|   if len(a) == 0 or len(b) == 0: return
|   unsafe
|   |   c.memcpy(data(a), data(b), 4)
[i32]main()
|   array<i32> a = [1]
|   if a[0] == 0: return 0
|   f(a, [0])
|   return 10 / a[0]
