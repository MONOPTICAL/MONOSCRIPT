// ошибка
[extern]c("c")
|   [i32]close(i32: fd)
|   [ptr<void>]memcpy(ptr<void>: to, ptr<void>: from, usize: n)

[void]f(array<i32>: a)
|   unsafe
|   |   c.close(-1)
|   if len(a) > 1: pop(a)
[i32]main()
|   array<i32> a = [1, 2]
|   for x in a
|   |   f(a)
|   return 0
