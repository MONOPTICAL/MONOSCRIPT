// expect-error: undeclared effect 'state.mutate'
[void]update(array<i32>: xs) @effects()
|   push(xs, 1)
