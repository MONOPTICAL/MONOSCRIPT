// Тут всё нужно: return после panic и while true просит сам компилятор, а выход под одну ОС не про другую
// expect: ok
// expect-quiet
// target: windows
[i32]stop()
|   panic("a")
|   return 0

[i32]forever()
|   while true
|   |   i32 x = 1
|   return 1

[i32]system()
|   comptime if target.os == "linux"
|   |   return 1
|   comptime if target.os == "windows"
|   |   return 2
|   return 3

[i32]main()
|   if system() == 0: return stop()
|   return forever()
