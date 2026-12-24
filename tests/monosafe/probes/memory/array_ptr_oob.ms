// ошибка
[i32]main()
|   array<i32> a = [1, 2]
|   unsafe
|   |   echo(cstr(load(ptrAdd(data(a), 2))))
|   return 1
