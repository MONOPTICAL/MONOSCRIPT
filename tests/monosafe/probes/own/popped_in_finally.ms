// ошибка
[i32]main()
|   array<i32> a = [1]
|   attempt
|   |   echo("x")
|   finally
|   |   pop(a)
|   return a[0]
