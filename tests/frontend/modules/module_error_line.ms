// expect-error: errline_lib.ms, line 5, column 6]: Type mismatch: expected i32, got string
// Ошибка в модуле пользователя показывает его файл и строку в нём, а не строку главного файла
use
|> errline_lib

[i32]main()
|   return bad()
