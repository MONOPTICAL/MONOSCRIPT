// Снаружи namespace короткого имени нет: только paint.Color
// expect-error: Unknown type: Color
[namespace]paint
|   [enum]Color
|   |   Red

[i32]main()
|   Color c = paint.Color.Red
|   return 0
