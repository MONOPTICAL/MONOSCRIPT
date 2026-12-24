// ошибка
[void]die(string: s)
|   panic(s)
[i32]f(i32: n)
|   i32 k = n + 1
|   if k == 3: die("three")
|   return 0
[i32]main()
|   return f(2)
