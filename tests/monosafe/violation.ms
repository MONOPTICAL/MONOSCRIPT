[i32]divide(i32: a, i32: b)
|   requires b != 0
|   return a / b

[i32]main()
|   return divide(10, 0)
