// верно
use mono.core.strings
[string]escape(string: text)
|   StringBuilder sb = StringBuilder()
|   for c in text
|   |   sb.appendChar(c)
|   return sb.build()
[i32]main()
|   echo(escape("abc"))
|   return 0
