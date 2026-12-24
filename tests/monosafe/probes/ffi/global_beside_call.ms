// ошибка
[extern]c("c")
|   [i32]close(i32: fd)
|   [ptr<void>]memcpy(ptr<void>: to, ptr<void>: from, usize: n)

i32 level = 1
[void]f()
|   unsafe
|   |   c.close(-1)
|   level = 0
[i32]main()
|   level = 1
|   f()
|   return 10 / level
