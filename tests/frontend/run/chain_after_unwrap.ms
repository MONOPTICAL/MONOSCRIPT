// expect-output: box box! box! 2 5
// expect-output: 7 1 0
// expect-output: empty
// После ? цепочка идёт дальше: f()?.поле, f()?.метод(), f()?[i], сколько угодно раз подряд
[struct]Box
|   string name = "box"
|   array<i32> items = [1, 2]
|   [result<Box>]next()
|   |   return ok(self)
|   [string]title()
|   |   return self.name + "!"
|   [void]rename(string: name)
|   |   self.name = name

[result<Box>]box(i1: fail)
|   if fail: return err("empty")
|   return ok(Box())

[result<array<i32>>]numbers()
|   return ok([5, 6, 7])

[result<i32>]run()
|   echo(box(false)?.name + " " + box(false)?.title() + " " + box(false)?.next()?.next()?.title() + " " + box(false)?.items[1] + " " + numbers()?[0])
|   i32 last = numbers()?[2]
|   echo("" + last + " " + (true->i32) + " " + (false->u8))
|   box(false)?.rename("other")
|   echo(box(true)?.title())
|   return ok(last)

[i32]main()
|   result<i32> r = run()
|   echo(r.error)
|   return 0
