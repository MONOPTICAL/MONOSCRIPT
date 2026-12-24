// expect-error: Constant 'a' can only be passed to @pure functions, not mut
const array<i32> A = [1, 2, 3]
const array<array<i32>> N = [[1], [2]]
[struct]Box
|   array<i32> items = []
[void]mut(array<i32>: a)
|   push(a, 9)
[void]main()
|   const array<i32> a = [1]
|   func<void> g = [void]() -> mut(a)
