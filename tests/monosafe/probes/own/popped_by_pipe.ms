// ошибка
[i32]drop(array<i32>: x)
|   if len(x) > 0: pop(x)
|   return 1
[i32]main()
|   array<i32> a = [1]
|   a |> drop()
|   return a[0]
