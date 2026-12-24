// ошибка
use mono.core.strings
[void]f(StringBuilder: b)
|   b.clear()
[i32]main()
|   StringBuilder sb = StringBuilder("ab")
|   f(sb)
|   return sb.buffer[0]->i32
