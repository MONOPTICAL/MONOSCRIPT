// expect-error: 5: Struct already defined: a.P
[namespace]a
|   [struct]P
|   |   i32 x = 1
|   [struct]P
|   |   i32 x = 2
[i32]main()
|   return 0
