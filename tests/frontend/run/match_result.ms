// expect-output: 42
// expect-output: 1 parse
// expect-output: saved
// expect-output: 2 disk
// expect-output: ignored
// expect-output: 3
// expect-output: bad
// expect-output: 5
// expect-quiet
use mono.core.parse

[result<i32>]read(string: text)
|   if text == "": return err(1, "parse")
|   return parse.int32(text)

[void]show(string: text)
|   match read(text)
|   |   ok(value): echo("" + value)
|   |   err(error): echo("" + error.code + " " + error.error)

[result<void>]save(i1: works)
|   if works: return ok()
|   return err(2, "disk")

[void]keep(i1: works)
|   match save(works)
|   |   err(error): echo("" + error.code + " " + error.error)
|   |   ok(): echo("saved")

[string]why(result<i32>: r) @pure
|   match r
|   |   ok(_): return "fine"
|   |   err(error): return error.error

[result<array<i32>>]list()
|   return ok([1, 2, 3])

[i32]strictly(result<i32>: r) @strict
|   match r
|   |   ok(value): return value
|   |   err(_): return 0

[i32]main()
|   show("42")
|   show("")
|   keep(1)
|   keep(0)
|   match read("x")
|   |   ok(value): echo("" + value)
|   |   else: echo("ignored")
|   match list()
|   |   ok(items)
|   |   |   echo("" + len(items))
|   |   err(_): echo("wrong")
|   echo(why(err("bad")))
|   f ^= [i32](string: text):
|   |   match read(text)
|   |   |   ok(value): return value
|   |   |   err(_): return -1
|   echo("" + f("5"))
|   return 0
