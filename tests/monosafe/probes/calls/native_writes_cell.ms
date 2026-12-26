// ошибка
use mono.core.bytes
[void]put(bytes: b)
|   _ ^= b.writeU16LE(0, 0->u16)
[i32]main()
|   bytes b = bytes()
|   array<u8> data = [1->u8, 2->u8]
|   b.data = data
|   for i in range(2)
|   |   echo("" + 10 / data[0])
|   |   put(b)
|   return 0
