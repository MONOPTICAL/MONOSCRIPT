[extern]libc("c")
|   [ptr<void>]malloc(usize: n)
|   [void]free(ptr<void>: p)
[i32]main()
|   unsafe
|   |   ptr<void> p = libc.malloc(16->usize)
|   |   if ptrNull(p): return 0
|   |   ptr<void> alias = p
|   |   libc.free(p)
|   |   libc.free(alias)
|   return 0
