// expect: ok
// unknown в @effects: автор сам соглашается, что не знает, что делает чужой код
[extern]c("c")
|   [i32]puts(cstr: text) @effects(io.stdout)

[void]show() @strict @effects(ffi, io.stdout, mem.unsafe, unknown)
|   unsafe
|   |   c.puts("x")

[i32]main()
|   return 0
