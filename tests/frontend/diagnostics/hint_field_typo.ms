// expect-error: did you mean 'age'?
[struct]P
|   i32 age = 1

[i32]main()
|   P p = P()
|   return p.aeg
