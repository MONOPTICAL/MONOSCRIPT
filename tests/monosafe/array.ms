[i32]get(array<i32>: a,i32: i)
|   requires i >= 0 and i < len(a)
|   return a[i]
[i32]main()
|   array<i32> a = [4,5]
|   return get(a,1)
