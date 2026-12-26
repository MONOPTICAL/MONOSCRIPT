// ошибка, strict молчит
[i32]main()
|   chan<i32> c = chan(1)
|   close(c)
|   send(c, 1)
|   return 0
