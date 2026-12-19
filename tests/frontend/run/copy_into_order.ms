// expect-output: 1
// expect-output: 2
// expect-output: 3
// expect-output: 4
// expect-output: 5
// expect-output: 42
// expect-output: 3
// expect-output: 42
[array<i32>]source()
|   echo("3")
|   return [42]

[i32]offset(i32: step)
|   echo(cstr(step))
|   return 0

[array<i32>]target(array<i32>: dst)
|   echo("1")
|   return dst

[i32]grow(array<i32>: dst)
|   echo("5")
|   resize(dst, 20)
|   return 1

[i32]main()
|   array<i32> a = []
|   copyInto(target(a), offset(2), source(), offset(4), grow(a))
|   echo(cstr(a[0]))
|   copyInto(a, 1, source())
|   echo(cstr(a[1]))
|   return 0
