// expect-output: 10
// Константы и значения enum задача читать может: их никто не меняет
const i32 LIMIT = 10

[enum]Color
|   Red = 0
|   Blue = 1

[i32]pick()
|   Color c = Color.Blue
|   if c == Color.Blue
|   |   return LIMIT
|   return 0

[i32]main()
|   t ^= spawn(pick)
|   echo(cstr(wait(t)? else -1))
|   return 0
