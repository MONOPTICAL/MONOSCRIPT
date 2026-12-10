// expect-output: 5
// expect-output: say hi
// expect-output: 6 22
// expect-output: 100
// expect-output: 7
// expect-output: dbl=8
// func из поля, map и массива зовётся сразу: h.run(4), table["k"](3), fs[0](10)
[struct]Handler
|   func<i32, i32> run = [i32](i32: x) -> x + 1
|   func<string, void> say = [void](string: s) -> echo("say " + s)
|   [i32]twiceRun(i32: x)
|   |   return self.run(self.run(x))

[struct]Box
|   Handler h = Handler()

[i32]twice(i32: x)
|   return x * 2

[i32]main()
|   Handler h = Handler()
|   echo(cstr(h.run(4)))
|   h.say("hi")
|   map<string, func<i32, i32>> table = {"t": twice, "inc": [i32](i32: x) -> x + 1}
|   array<func<i32, i32>> fs = [twice]
|   i32 r = fs[0](10) + table["inc"](1)
|   echo(cstr(table["t"](3)) + " " + r)
|   h.run = [i32](i32: x) -> x * 10
|   echo("" + (h.twiceRun(4) + 1) / 4)
|   Box b = Box()
|   echo(cstr(b.h.twiceRun(5)))
|   fs[0](1)
|   echo("dbl=" + fs[0](4))
|   return 0
