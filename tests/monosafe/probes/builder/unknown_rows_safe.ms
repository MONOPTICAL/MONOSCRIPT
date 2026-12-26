// верно
use mono.core.strings
[string]f(array<string>: rows)
|   StringBuilder sb = StringBuilder()
|   for r in rows
|   |   if !sb.fits(len(r)): return "too long"
|   |   sb.append(r)
|   return sb.build()
[i32]main()
|   echo(f(["a", "b"]))
|   return 0
