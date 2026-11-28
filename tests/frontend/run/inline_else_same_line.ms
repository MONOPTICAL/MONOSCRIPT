// expect-output: 3 4 5
// expect-output: neg zero pos
// expect-output: big mid small
// expect-output: i=0
// expect-output: i=2
// expect-output: end
[i32]abs(i32: i)
|   if i<0: return i * (-1) else: return i

[string]sign(i32: n)
|   if n < 0: return "neg" else if n == 0: return "zero" else: return "pos"

[string]big(i32: n)
|   if n > 100: return "big" else if n > 10: return "mid"
|   else: return "small"

[i32]main()
|   i32 x = 0
|   if x == 0: x = 5 else: x = 7
|   echo("" + abs(-3) + " " + abs(4) + " " + x)
|   echo(sign(-1) + " " + sign(0) + " " + sign(2))
|   echo(big(500) + " " + big(50) + " " + big(1))
|   for i in range(3)
|   |   if i == 1: continue else: echo("i=" + i)
|   echo("end")
|   return 0
