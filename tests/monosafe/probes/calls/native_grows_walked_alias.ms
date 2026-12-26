// ошибка
use mono.core.bytes
[i32]main()
|   bytes b = bytes()
|   array<u8> data = [1->u8, 2->u8]
|   b.data = data
|   for x in data
|   |   b.append([9->u8])
|   |   echo("" + x)
|   return 0
