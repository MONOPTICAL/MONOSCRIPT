// expect-error: Field Handler.run expects 1 arguments, got 2
[struct]Handler
|   func<i32, i32> run = [i32](i32: x) -> x + 1

[i32]main()
|   Handler h = Handler()
|   return h.run(4, 5)
