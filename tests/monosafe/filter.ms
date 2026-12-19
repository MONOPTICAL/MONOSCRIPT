use mono.core.arrays

[i32]main()
|   array<i32> a = [1, 2, 3]
|   b ^= arrays.filter(a, [i1](i32: x) -> x > 1)
|   c ^= arrays.mapped(b, [i32](i32: x) -> x + 1)
|   return len(c)
