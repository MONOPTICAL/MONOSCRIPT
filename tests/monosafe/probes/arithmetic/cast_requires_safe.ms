// верно
[u8]f(float: x)
|   requires x > -1.0 and x < 256.0
|   return x->u8
[i32]main()
|   return f(0.5)->i32
