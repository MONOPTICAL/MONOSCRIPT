// expect-error: Pure function cannot call func field H.run
[struct]H
|   func<i32, i32> run = [i32](i32: x):
|   |   echo("side effect")
|   |   return x

[i32]loud(i32: x)
|   echo("l")
|   return x

[i32]p(H: h) @pure
|   return h.run(4)

[i32]main()
|   return p(H())
