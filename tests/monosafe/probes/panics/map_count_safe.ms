// верно
[i32]main()
|   map<i32, i32> seen = {}
|   array<i32> xs = [1, 2, 1]
|   for x in xs
|   |   if has(seen, x): seen[x] += 1
|   |   else: seen[x] = 1
|   return 0
