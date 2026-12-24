use mono.core.strings
[i32]main()
|   StringBuilder sb = StringBuilder("ab")
|   sb.append("cd")
|   echo(sb.build())
|   echo(strings.substr("hello", 1, 3))
|   echo(cstr(strings.indexOf("hello", "ll")))
|   echo(cstr(strings.startsWith("hello", "he")))
|   echo(cstr(strings.endsWith("hello", "lo")))
|   echo(cstr(strings.count("hello", "l")))
|   echo(strings.trim(" x "))
|   echo(cstr(len(strings.split("a,b", ","))))
|   echo(cstr(len(strings.toArray("abc"))))
|   return 0
