// верно
[i32]f(array<i32>: a, i32: z)
|   if len(a) == 0 or z <= 0: return 0
|   attempt
|   |   echo("body")
|   panic e
|   |   echo("p")
|   return a[0] / z
[i32]main()
|   return f([0], 1)
