// expect-error: Cannot modify member of constant variable: row
const array<i32> A = [1, 2, 3]
const array<array<i32>> N = [[1], [2]]
[struct]Box
|   array<i32> items = []
[void]mut(array<i32>: a)
|   push(a, 9)
[void]main()
|   for row in N
|   |   push(row, 1)
