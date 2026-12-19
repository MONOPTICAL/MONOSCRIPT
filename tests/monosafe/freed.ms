[extern]libc("c")
|   [ptr<void>]malloc(usize: n)
|   [void]free(ptr<void>: p)
|   [ptr<void>]memmove(ptr<void>: dst, ptr<void>: src, usize: n)
[i32]main()
|   unsafe
|   |   ptr<void> p = libc.malloc(8->usize)
|   |   if ptrNull(p): return 0
|   |   libc.memmove(p, data("abc"), 3->usize)
|   |   libc.free(p)
|   |   libc.memmove(p, data("abc"), 3->usize)
|   return 0
