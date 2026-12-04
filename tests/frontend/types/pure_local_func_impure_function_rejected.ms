// expect-error: Pure function cannot keep impure function loud in f
[struct]H
|   func<i32, i32> run = [i32](i32: x):
|   |   echo("side effect")
|   |   return x

[i32]loud(i32: x)
|   echo("l")
|   return x

[i32]p(i32: x) @pure
|   func<i32, i32> f = loud
|   return f(x)

[i32]main()
|   return p(1)
