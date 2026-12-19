// expect: ok
[result<string>]read(string: path) @effects(fs.*)
|   return readFile(path)

[i32]main() @effects(fs.*)
|   data ^= read("foo")
|   return 0
