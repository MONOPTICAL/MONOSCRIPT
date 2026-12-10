// Цепочка из 3 и более частей склеивается одним scat_n
// expect-output: g1-x
// expect-output: abc
// expect-output: n=5, f=2.5!
// expect-output: [1][2][3]
// expect-output: ab-cd
// expect-output: =
// expect-output: 012345678901234567890123456789
// expect-output: s=x-y-z
// expect-output: index 9 out of bounds (len 3)
string g = "g" + 1 + "-" + "x"

[string]tag(array<i32>: log, i32: n)
|   push(log, n)
|   return "[" + n + "]"

[i32]main()
|   echo(g)
|   echo("a" + "b" + "c")
|   n ^= 5
|   echo("n=" + n + ", f=" + 2.5 + "!")
|
|   array<i32> log = []
|   echo(tag(log, 1) + tag(log, 2) + tag(log, 3))
|   if log[0] != 1 or log[1] != 2 or log[2] != 3: echo("wrong order")
|
|   string a = "ab"
|   echo(a + ("-" + "cd"))
|   echo("=" + "" + "")
|
|   string acc = ""
|   for i in range(3)
|   |   for j in range(10)
|   |   |   acc = acc + "" + j
|   echo(acc)
|
|   string s = "s="
|   s += "x" + "-" + "y" + "-" + "z"
|   echo(s)
|
|   attempt
|   |   string t = "abc"
|   |   echo("a" + t[9] + "c")
|   panic info
|   |   echo(info.message)
|   return 0
