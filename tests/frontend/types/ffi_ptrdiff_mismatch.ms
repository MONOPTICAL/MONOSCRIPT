// expect-error: matching non-void
[i32]main()
|   ptr<i32> a = null
|   ptr<char> b = null
|   unsafe
|   |   return (a - b)->i32
