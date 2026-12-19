[u8]increment(u8: n)
|   requires n < 255->u8
|   ensures result > old(n)
|   return n + 1->u8

[i32]main()
|   return increment(0->u8)->i32 - 1
