// верно
use mono.core.bytes
[i32]add(bytes: b, string: name)
|   b.append([len(name)->u8])
|   return len(name)
[i32]main()
|   bytes b = bytes()
|   array<string> names = ["a", "bc"]
|   for name in names
|   |   echo("" + add(b, name))
|   return 0
