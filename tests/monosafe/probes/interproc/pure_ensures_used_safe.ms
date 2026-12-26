// верно
[i32]pick(i32: n) @pure
|   requires n > 0
|   ensures result >= 0 and result < 1
|   return 0
[i32]main()
|   array<i32> b = [0]
|   return b[pick(4)]
