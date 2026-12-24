// expect-error: 6: Cannot infer type T of count from its arguments
[i32]count<T>(array<T>: x)
|   return len(x)

[i32]main()
|   return count([[]])
