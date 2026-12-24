// ошибка
use mono.core.strings
[i32]main()
|   StringBuilder sb = StringBuilder()
|   sb.reserve(-1)
|   return sb.length()
