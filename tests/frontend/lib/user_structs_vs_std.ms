// expect-output: 6
// expect-output: {"a":[1,2.5,"s"]}
// expect-output: true
// Свои Value, Reader и FileInfo не мешают json.Value, json.Reader и fs.FileInfo
use mono.json, mono.core.fs

[struct]Value
|   i32 x = 1
[struct]Reader
|   i32 y = 2
[struct]FileInfo
|   i32 z = 3

[i32]main()
|   json.Value v = json.parse("{\"a\": [1, 2.5, \"s\"]}")? else: return 1
|   echo(cstr(Value().x + Reader().y + FileInfo().z))
|   echo(json.stringify(v))
|   fs.FileInfo info = fs.stat(".")? else: return 2
|   echo(cstr(info.isDir))
|   return 0
