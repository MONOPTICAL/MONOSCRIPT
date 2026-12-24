// expect-output: true
// expect-output: 2
[struct]P
|   array<i32> xs = []
[result<P>]make(i32: n)
|   if n > 0
|   |   return ok(P())
|   return err("no")
[void]main()
|   result<P> bad = make(0)
|   result<P> good = make(1)
|   task<result<P>> t = spawn([result<P>]() -> make(0))
|   echo(cstr(wait(t).ok))
|   task<i32> u = spawn([i32]() -> len(good.value.xs) + len(bad.error))
|   echo(cstr(wait(u).value))
