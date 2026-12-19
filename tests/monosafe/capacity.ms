[i32]size(i32: n)
|   requires n >= 0
|   i32 limit = n
|   array<i32> a = make<i32>(0)
|   reserve(a,limit)
|   return capacity(a)

[i32]threshold(array<i32>: a)
|   requires capacity(a) >= 4
|   return 0

[i32]main()
|   array<i32> nums = make<i32>(0)
|   reserve(nums,4)
|   return threshold(nums)
