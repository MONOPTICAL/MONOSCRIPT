// expect-output: 3
// expect-output: 7
// После i16 остаток строки читается с верного места: комментарий закрывается, |> и строки работают
[i16]inc(i16: x)
|   return (x + 1)->i16

[i32]main()
|   i16 x = 1 /* c */
|   i16 y = x |> inc |> inc /* d */
|   echo(cstr(y))
|   i16 z = 7 // хвост
|   echo(cstr(z))
|   return 0
