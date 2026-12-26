// expect-error: undeclared effect 'unknown' in show
// Чужому extern не верим: что бы он о себе ни написал, он может сделать что угодно
[extern]c("c")
|   [i32]puts(cstr: text) @effects(io.stdout)

[void]show() @effects(ffi, io.stdout, mem.unsafe)
|   unsafe
|   |   c.puts("x")

[i32]main()
|   return 0
