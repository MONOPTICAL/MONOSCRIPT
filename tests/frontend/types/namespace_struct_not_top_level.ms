// expect-error: 8: Type mismatch: expected P, got a.P
[struct]P
|   i32 x = 100
[namespace]a
|   [struct]P
|   |   i32 x = 1
[i32]main()
|   P p = a.P()
|   return 0
