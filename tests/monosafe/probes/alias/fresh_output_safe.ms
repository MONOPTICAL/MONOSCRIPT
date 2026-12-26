// верно
[array<i32>]twice(array<i32>: a)
|   array<i32> out = []
|   if len(a) == 0: return out
|   push(out, 1)
|   push(out, a[0])
|   return out
[i32]main()
|   return len(twice([1])) - 2
