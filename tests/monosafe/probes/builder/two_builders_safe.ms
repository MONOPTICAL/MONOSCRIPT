// верно
use mono.core.strings
[i32]main()
|   StringBuilder a = StringBuilder("x")
|   StringBuilder b = StringBuilder()
|   b.append("yz")
|   a.append(b.build())
|   b.clear()
|   return a.buffer[2]->i32 - 122
