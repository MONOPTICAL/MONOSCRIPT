// enum внутри namespace в одном файле: короткое имя внутри, полное снаружи, @pure, каст внутри namespace, задача
// expect-output: 1 green
// expect-output: 2 true
// expect-output: 1
[namespace]paint
|   [enum]Color
|   |   Red
|   |   Green
|   |   Blue
|
|   [string]name(Color: c) @pure
|   |   if c == Color.Red: return "red"
|   |   if c == paint.Color.Green: return "green"
|   |   return "blue"
|
|   [Color]fromIndex(i32: i) @pure
|   |   return i->Color

[i32]main()
|   paint.Color c = paint.Color.Green
|   echo(cstr(c) + " " + paint.name(c))
|   echo(cstr(paint.fromIndex(2)) + " " + cstr(paint.fromIndex(2) == paint.Color.Blue))
|   t ^= spawn([i32]() -> paint.Color.Green->i32)
|   echo(cstr(wait(t)? else -1))
|   return 0
