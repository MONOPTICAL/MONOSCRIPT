// верно
[i32]color(i32: n)
|   requires n >= 0
|   i32 k = n % 3
|   if k == 0: return 0
|   if k == 1: return 1
|   if k == 2: return 2
|   panic("impossible")
|   return 9
[i32]main()
|   return color(3)
