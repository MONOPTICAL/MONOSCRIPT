[extern]libc("c")
|   [ptr<void>]memcpy(ptr<void>: d, ptr<void>: s, usize: n)
[i32]main()
|   array<i32> a = [1, 2]
|   array<i32> b = make<i32>(2)
|   unsafe
|   |   libc.memcpy(ptrAdd(data(a),1), data(a), 4->usize)
|   for i in range(0, len(a))
|   |   echo(cstr(a[i]))
|   return 0
