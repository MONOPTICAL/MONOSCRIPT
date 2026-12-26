// ошибка
use mono.core.bytes
[void]grow(bytes: b)
|   b.append([9->u8])
[i32]main()
|   bytes b = bytes()
|   b.append([1->u8, 2->u8])
|   for x in b.data
|   |   grow(b)
|   |   echo("" + x)
|   return 0
