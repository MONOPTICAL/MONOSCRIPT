[i32]positive(i32: n)
|   requires n > 0
|   return n

[i32]main()
|   for i in range(0)
|   |   positive(0)
|   for i in range(4)
|   |   if i == 0: continue
|   |   positive(i)
|   while false
|   |   positive(0)
|   return 0
