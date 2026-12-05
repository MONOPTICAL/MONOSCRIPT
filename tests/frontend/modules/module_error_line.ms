// expect-error: errline_lib.ms:5:13
// Ошибка в модуле пользователя показывает его файл и строку в нём, а не строку главного файла
use
|> errline_lib

[i32]main()
|   return bad()
