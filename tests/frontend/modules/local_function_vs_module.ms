// expect-output: 12 777 888
// Локальная collide_lib звалась внутри collide_lib::local1, как функция local1 из модуля, и вызов уходил в чужую
use collide_lib

[i32]first()
|   [i32]collide_lib()
|   |   return 777
|   return collide_lib()

[i32]second()
|   [i32]collide_lib()
|   |   return 888
|   return collide_lib()

[i32]main()
|   echo(viaModule() + " " + first() + " " + second())
|   return 0
