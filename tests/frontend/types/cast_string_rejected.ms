// expect-error: Cannot cast string to i32
[i32]main()
|   string s = "5"
|   i32 x = s->i32
|   return x
