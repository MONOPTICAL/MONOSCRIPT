// ошибка
[result<i32>]no()
|   return err(1, "x")
[i32]main()
|   result<i32> r = ok(1)
|   attempt
|   |   r = no()
|   panic e
|   |   echo("p")
|   return r.value
