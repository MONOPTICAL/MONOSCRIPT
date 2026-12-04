// expect-error: Type mismatch
[struct]Handler
|   func<i32, i32> run = [i32](i32: x) -> x + 1

[i32]main()
|   Handler h = Handler()
|   return h.run("four")
