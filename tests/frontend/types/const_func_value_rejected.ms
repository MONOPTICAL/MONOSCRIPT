// expect-error: Constant 'A' can only be passed to @pure functions, not the func value g
const array<i32> A = [1, 2, 3]
const array<array<i32>> N = [[1], [2]]
[struct]Box
|   array<i32> items = []
[void]mut(array<i32>: a)
|   push(a, 9)
[void]main()
|   func<array<i32>, void> g = [void](array<i32>: a) -> push(a, 1)
|   g(A)
