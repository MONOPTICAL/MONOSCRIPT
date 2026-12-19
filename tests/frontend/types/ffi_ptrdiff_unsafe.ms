// expect-error: requires unsafe
[i32]main()
|   ptr<i32> a = null
|   ptr<i32> b = null
|   return (a - b)->i32
