[array<i32>]twice(array<i32>: a)
|   array<i32> result = []
|   for x in a
|   |   push(result, x)
|   |   push(result, x)
|   return result

[i32]main()
|   return 0
