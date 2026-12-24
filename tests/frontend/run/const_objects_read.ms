// expect-output: 3 1 2 4 3
// expect-output: 1
// expect-output: 2
// expect-output: true 2 6 a
use
|> mono.core.arrays
|> mono.core.maps

const array<i32> A = [1, 2, 3]
const array<array<i32>> N = [[1], [2]]
const map<string, array<i32>> M = {"a": [1]}
[i32]read(array<i32>: a) @pure
|   return len(a)
[void]main()
|   array<i32> b = copy(A)
|   push(b, 1)
|   const array<i32> same = A
|   echo(cstr(A |> read()) + " " + cstr(read(N[0])) + " " + cstr(len(N)) + " " + cstr(len(b)) + " " + cstr(len(same)))
|   for row in N
|   |   echo(cstr(row[0]))
|   echo(cstr(arrays.contains(A, 2)) + " " + cstr(arrays.indexOf(A, 3)) + " " + cstr(arrays.sum(A)) + " " + maps.keys(M)[0])
