// верно
[i32]main()
|   array<i32> a = [0]
|   attempt
|   |   echo("hi")
|   finally
|   |   echo("bye")
|   return a[0]
