// expect-error: Pure function can keep only a lambda, a func parameter or a @pure function in f
[struct]H
|   func<i32, i32> run = [i32](i32: x):
|   |   echo("side effect")
|   |   return x

[i32]loud(i32: x)
|   echo("l")
|   return x

[i32]p(H: h) @pure
|   func<i32, i32> f = h.run
|   return f(4)

[i32]main()
|   return p(H())
