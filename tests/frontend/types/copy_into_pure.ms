// expect-error: cannot modify object
[void]change(array<i32>: a) @pure
|   copyInto(a, 0, a)

[i32]main()
|   return 0
