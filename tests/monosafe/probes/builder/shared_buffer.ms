// ошибка
use mono.core.strings
[i32]main()
|   StringBuilder sb = StringBuilder("ab")
|   array<char> x = sb.buffer
|   pop(x)
|   pop(x)
|   return sb.buffer[0]->i32
