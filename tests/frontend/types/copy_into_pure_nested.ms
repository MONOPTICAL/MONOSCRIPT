// expect-error: new reference
[void]change(array<array<i32>>: a) @pure
|   array<array<i32>> dst = make<array<i32>>(len(a))
|   copyInto(dst, 0, a)

[i32]main()
|   return 0
