// expect-error: 3: A generic struct cannot be declared inside a generic function or struct
[T]f<T>(T: x)
|   [struct]Box<U>
|   |   U v = 0
|   return x

[i32]main()
|   return f(3)
