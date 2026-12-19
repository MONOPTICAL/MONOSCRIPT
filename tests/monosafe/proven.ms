[i32]divide(i32: a, i32: b)
|   requires b != 0
|   return a / b

[i32]calculate(i32: x)
|   if x > 10
|   |   return divide(100, x - 5)
|   return 0

[i32]bounded(i32: x) @pure
|   ensures result >= 0 and result < 64
|   return x band 63

[i32]main()
|   return calculate(0)
