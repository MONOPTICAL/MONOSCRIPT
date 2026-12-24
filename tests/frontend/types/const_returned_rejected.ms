// expect-error: Constant 'A' could be changed through this reference
const array<i32> A = [1]
[array<i32>]get()
|   return A
[void]main()
|   _ ^= get()
