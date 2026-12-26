// ошибка
use mono.core.strings
[i32]main()
|   StringBuilder sb = StringBuilder()
|   for i in range(3)
|   |   sb.append("ab")
|   |   if i == 2: sb.clear()
|   return sb.buffer[0]->i32
