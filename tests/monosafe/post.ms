[i32]bad(i32: x)
|   ensures result != x
|   return x

[i32]main()
|   return bad(1)
