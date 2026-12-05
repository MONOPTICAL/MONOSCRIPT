// expect-error: add takes (i32: a, i32: b)
[i32]add(i32: a, i32: b)
|   return a + b

[i32]main()
|   return add(1)
