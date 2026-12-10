// expect-error: multiline_string_line_after.ms:7:13
// Ошибка после многострочной строки указывает на свою строку: номера строк не сдвигаются
[i32]main()
|   string s =
|   |   \\one
|   |   \\two
|   i32 x = "bad"
|   return 0
