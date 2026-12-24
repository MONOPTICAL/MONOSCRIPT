// верно
[i32]f(array<i32>: a, i32: w, i32: x, i32: y)
|   requires w > 0 and w < 1000 and x >= 0 and x < w and y >= 0 and y < 1000 and len(a) == w * 1000
|   return a[y * w + x]
[i32]main()
|   return f(make<i32>(2000), 2, 1, 1)
