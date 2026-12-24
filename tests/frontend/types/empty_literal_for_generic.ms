// expect-error: 6: Cannot infer type T of same from its arguments
[T]same<T>(T: x)
|   return x

[i32]main()
|   a ^= same([])
|   return 0
