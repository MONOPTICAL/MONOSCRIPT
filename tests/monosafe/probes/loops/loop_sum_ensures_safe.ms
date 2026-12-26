// верно
[i32]count(array<i32>: a)
|   ensures result >= 0 and result <= len(a)
|   i32 n = 0
|   for x in a
|   |   if x > 0: n += 1
|   return n
[i32]main()
|   return count([1]) - 1
