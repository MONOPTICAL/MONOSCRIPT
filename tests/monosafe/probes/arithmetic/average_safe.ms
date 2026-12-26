// верно
[i32]avg(array<i32>: a)
|   if len(a) == 0: return 0
|   i32 s = 0
|   for x in a
|   |   s += x
|   return s / len(a)
[i32]main()
|   return avg([0])
