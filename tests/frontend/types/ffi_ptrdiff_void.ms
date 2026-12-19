// expect-error: matching non-void
[i32]main()
|   ptr<void> a = null
|   ptr<void> b = null
|   unsafe
|   |   return (a - b)->i32
