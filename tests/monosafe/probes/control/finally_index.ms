// ошибка
[i32]f(array<i32>: a)
|   attempt
|   |   echo("x")
|   finally
|   |   echo(cstr(a[0]))
|   return 0
[i32]main()
|   return f([])
