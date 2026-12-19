[extern]libc("c")
|   [i32]memcmp(ptr<void>: lhs, ptr<void>: rhs, usize: n)
[i32]main()
|   unsafe
|   |   return libc.memcmp(data("a"),data("a"),1->usize)
