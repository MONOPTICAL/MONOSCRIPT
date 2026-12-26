// expect-output: no 7 no no 5 2 no
[struct]Job
|   [result<i32>]run(i1: good)
|   |   r ^= f(good)
|   |   return r
[result<i32>]f(i1: good)
|   if good: return ok(5)
|   return err("no")
[string]text(result<i32>: r)
|   return r.error
[result<i32>]pass()
|   result<i32> r = f(false)
|   i32 x = r?
|   return ok(x)
[result<i32>]closes()
|   final result<i32> last
|   attempt
|   |   f(true)?
|   finally
|   |   last = f(false)
|   return last
[void]main()
|   a ^= f(false)
|   string first = a.error
|   b ^= f(false)
|   i32 second = b ? else 7
|   c ^= f(false)
|   d ^= pass()
|   e ^= f(true)
|   func<i32> g = [i32]() -> e.value
|   i32 good = 0
|   for i in range(3)
|   |   r ^= f(i > 0)
|   |   if r.ok: good += 1
|   _ ^= f(false)
|   j ^= Job().run(true)
|   if !j.ok: echo("bad")
|   echo(first + " " + cstr(second) + " " + text(c) + " " + d.error + " " + cstr(g()) + " " + cstr(good) + " " + closes().error)
