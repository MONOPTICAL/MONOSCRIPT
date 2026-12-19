[i32]positive(i32: n)
|   requires n > 0
|   return n
[i32]main()
|   i32 i = 0
|   while i < 2
|   |   positive(0)
|   |   i += 1
|   return 0
