// верно
[i32]pick(array<i32>: a)
|   requires len(a) > 0
|   ensures result >= 0 and result < 1
|   push(a, 1)
|   return 0
[i32]main()
|   array<i32> a = [0]
|   array<i32> b = [0]
|   return b[pick(a)]
