// верно
[array<i32>]two()
|   ensures len(result) == 2
|   return [0, 1]
[i32]main()
|   array<i32> a = two()
|   return a[0]
