// expect-error: 9: Struct name 'P' is ambiguous: a.P or b.P
[namespace]a
|   [struct]P
|   |   i32 x = 1
[namespace]b
|   [struct]P
|   |   i32 x = 2
[i32]main()
|   P p = a.P()
|   return p.x
