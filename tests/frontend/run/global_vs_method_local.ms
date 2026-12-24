// expect-output: 7.5 ab 3 1 2 | 100 s
// Методы генерируются после глобальных: их локальные переменные не должны превращаться в одноимённые глобальные
[struct]S
|   f64 n = 7.5
|   [f64]number()
|   |   f64 x = self.n
|   |   return x
|   [string]blocks(i32: k)
|   |   if k == 1
|   |   |   string x = "a"
|   |   |   x = x + "b"
|   |   |   return x
|   |   i32 y = 1
|   |   for i in range(2)
|   |   |   y += 1
|   |   return cstr(y)
|   [i32]literal()
|   |   array<i32> y = [1, 2]
|   |   return y[0]
|   [i32]captured()
|   |   i32 x = 2
|   |   func<i32> f = [i32]() -> x
|   |   return f()

i32 x = 100
string y = "s"

[i32]main()
|   s ^= S()
|   echo(cstr(s.number()) + " " + s.blocks(1) + " " + s.blocks(2) + " " + s.literal() + " " + s.captured() + " | " + x + " " + y)
|   return 0
