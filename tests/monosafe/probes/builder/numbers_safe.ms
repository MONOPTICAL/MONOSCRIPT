// верно
use mono.core.strings
[string]f(i32: n)
|   if n > 1000: return ""
|   StringBuilder sb = StringBuilder()
|   for i in range(n)
|   |   sb.append(cstr(i))
|   |   sb.append(", ")
|   return sb.build()
[i32]main()
|   echo(f(5))
|   return 0
