// expect: ok
[result<string>]read(string: path) @effects(fs.*)
|   return readFile(path)

[i32]main() @effects(fs.*)
|   _ ^= read("foo")
|   return 0
