// expect-error: Pure function cannot call impure function: echo
// Лямбда внутри @pure тоже @pure
[i32]p(i32: x) @pure
|   func<i32, i32> f = [i32](i32: v):
|   |   echo("side")
|   |   return v
|   return f(x)

[i32]main()
|   return p(1)
