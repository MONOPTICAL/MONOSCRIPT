// expect-output: requires failed in divide
[i32]divide(i32: a, i32: b)
|   requires b != 0
|   requires !(a == -2147483648 and b == -1)
|   ensures result == a / b
|   return a / b

[i32]main()
|   attempt
|   |   return divide(-2147483648, -1)
|   panic info
|   |   echo(info.message)
|   return 0
