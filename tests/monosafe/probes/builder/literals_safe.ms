// верно
use mono.core.strings
[i32]main()
|   StringBuilder sb = StringBuilder(128)
|   sb.append("port")
|   sb.appendChar('=')
|   sb.appendLine(cstr(8080))
|   echo(sb.build())
|   return 0
