// expect-error: undeclared effect 'env.read'
[extern]c("c")
|   [usize]strlen(cstr: text) @effects(env.read)

[i32]main() @effects(ffi, mem.unsafe)
|   unsafe
|   |   return c.strlen("x")->i32
