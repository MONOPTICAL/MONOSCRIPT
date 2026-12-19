// expect-error: source of type array<i32>
[i32]main()
|   array<i32> a = []
|   array<u32> b = []
|   copyInto(a, 0, b)
|   return 0
