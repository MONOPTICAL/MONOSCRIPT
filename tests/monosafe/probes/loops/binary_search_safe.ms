// верно, как повезёт
[i32]find(array<i32>: a, i32: x)
|   i32 lo = 0
|   i32 hi = len(a)
|   while lo < hi
|   |   i32 mid = lo + (hi - lo) / 2
|   |   if a[mid] == x: return mid
|   |   if a[mid] < x: lo = mid + 1
|   |   else: hi = mid
|   return -1
[i32]main()
|   return find([1, 2, 3], 1)
