// expect-error: 4: Unexpected 'else' after else branch
[i32]main()
|   i32 x = 1
|   if x > 0: echo("a") else: echo("b") else: echo("c")
|   return 0
