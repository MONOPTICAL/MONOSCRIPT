// Значение поля по умолчанию не вычисляется, если init сразу перезаписывает поле,
// но только для литералов и только пока init не обращался к self
// expect-output: 7 3
// expect-output: 11
// expect-output: 2 x
// expect-output: calls 1
// expect-output: 5 9
// expect-output: 1 2
// expect-output: 0 a
[struct]Pair
|   i32 a = 1
|   i32 b = 2
|   [void]init(i32: a)
|   |   self.a = a
|   |   self.b = self.a - 4

[struct]Bump
|   i32 n = 10
|   [void]init(i32: k)
|   |   self.n = self.n + k

[struct]Tags
|   array<string> items = ["default"]
|   i32 count = 0
|   [void]init(array<string>: items)
|   |   self.items = items
|   |   self.count = len(items)

i32 calls = 0

[i32]tick()
|   calls = calls + 1
|   return 5

[struct]Side
|   i32 v = tick()
|   [void]init(i32: v)
|   |   self.v = v

[struct]Two
|   i32 x = 5
|   i32 y = 6
|   [void]init(i32: y)
|   |   self.y = y
|   [void]init()
|   |   self.x = self.x

[struct]Plain
|   i32 p = 1
|   i32 q = 2

[struct]Named
|   i32 n = 3
|   string s = "z"
|   [void]init(string: s)
|   |   self.n = 0
|   |   self.s = s

[i32]main()
|   Pair p = Pair(7)
|   echo("" + p.a + " " + p.b)
|   Bump b = Bump(1)
|   echo("" + b.n)
|   array<string> list = ["w", "x"]
|   Tags t = Tags(list)
|   echo("" + t.count + " " + t.items[1])
|   Side s = Side(8)
|   echo("calls " + calls)
|   Two two = Two(9)
|   echo("" + two.x + " " + two.y)
|   Plain plain = Plain()
|   echo("" + plain.p + " " + plain.q)
|   Named named = Named("a")
|   echo("" + named.n + " " + named.s)
|   return 0
