// ошибка
[ptr<i32>]mk()
|   i32 x = 5
|   unsafe
|   |   return addr(x)
[i32]main()
|   unsafe
|   |   echo(cstr(load(mk())))
|   return 1
