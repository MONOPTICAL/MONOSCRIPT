// expect-error: old() requires a scalar
[void]f(array<i32>: a)
|   ensures len(old(a)) == 1
|   return
