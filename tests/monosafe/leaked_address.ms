// Адрес отдают сразу в load, store или сокет: он нигде не остаётся, и доказательства работают как раньше
[extern]c("c")
|   [i32]setsockopt(i32: fd, i32: level, i32: name, ptr<void>: value, u32: size)

[i32]main()
|   array<i32> a = [1, 2]
|   i32 i = 0
|   unsafe
|   |   store(addr(i), 100)
|   |   c.setsockopt(-1, 1, 2, addr(i), 4)
|   |   echo(cstr(load(addr(i))))
|   i = 1
|   echo(cstr(a[i]))
|   return 0
