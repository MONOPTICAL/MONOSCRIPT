// expect-error: cannot modify object
[void]change(array<i32>: a) @pure
|   resize(a, 4)

[i32]main()
|   return 0
