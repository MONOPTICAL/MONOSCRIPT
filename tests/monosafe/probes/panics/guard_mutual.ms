// ошибка
[void]a1(i32: n)
|   b1(n)
[void]b1(i32: n)
|   if n < 0: panic("neg")
|   a1(n - 1)
[i32]main()
|   a1(2)
|   return 0
