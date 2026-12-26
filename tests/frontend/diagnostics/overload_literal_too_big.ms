// expect-error: 9: Value 300 does not fit in type
[string]f(i8: x)
|   return "i8"

[string]f(string: x)
|   return x

[i32]main()
|   echo(f(300))
|   return 0
