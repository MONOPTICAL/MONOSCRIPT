// expect-output: 1
// expect-output: 2
// expect-output: 3
// expect-output: 4
// expect-output: 3
// expect-output: true
[i32]size(i32: n)
|   echo(cstr(n))
|   return n

[i32]main()
|   array<i32> a = make<i32>(size(1), size(2))
|   resize(a, size(3))
|   reserve(a, size(4))
|   echo(cstr(len(a)))
|   i32 make = 2
|   echo(cstr(make < capacity(a)))
|   return 0
