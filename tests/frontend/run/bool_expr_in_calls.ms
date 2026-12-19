// expect-output: true
// expect-output: true
// expect-output: true i1
// expect-output: 1 i32
// expect-output: negative
// Сравнение в аргументе вызова обходится дважды и остаётся i1; в generic i1 от сравнения не расширяется до i32
[string]g<T>(T: b)
|   return cstr(b) + " " + typeof(b)

[i32]checked(i32: x)
|   if x < 0: panic("negative")
|   return x

[i32]main()
|   i32 s = 0
|   echo(cstr(s == 1 or s == 0))
|   echo(cstr(' ' == ' ' or 'a' == 'b'))
|   echo(g(1 == 1 or 1 == 2))
|   echo(g(1))
|   attempt
|   |   checked(-1)
|   panic info
|   |   echo(info.message)
|   return 0
