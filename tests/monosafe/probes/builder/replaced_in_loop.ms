// ошибка
use mono.core.strings
[i32]main()
|   StringBuilder sb = StringBuilder("abc")
|   for i in range(3)
|   |   sb = StringBuilder()
|   return sb.buffer[0]->i32
