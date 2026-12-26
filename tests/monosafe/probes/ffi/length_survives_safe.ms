// верно
[extern]c("c")
|   [i32]close(i32: fd)
|   [ptr<void>]memcpy(ptr<void>: to, ptr<void>: from, usize: n)

[void]f()
|   unsafe
|   |   c.close(-1)
[i32]main()
|   array<i32> a = [0]
|   for x in a
|   |   f()
|   return a[0]
