// верно
[i32]f(i32: n)
|   array<i32> a = make<i32>(256)
|   u8 low = n->u8
|   return a[low->i32]
[i32]main()
|   return f(12345)
