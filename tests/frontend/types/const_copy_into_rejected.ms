// expect-error: Constant 'N' could be changed through this reference
const array<i32> A = [1, 2, 3]
const array<array<i32>> N = [[1], [2]]
[struct]Box
|   array<i32> items = []
[void]mut(array<i32>: a)
|   push(a, 9)
[void]main()
|   array<array<i32>> b = [[0]]
|   copyInto(b, 0, N, 0, 1)
