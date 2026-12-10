// expect-error: multiline_lib.ms:9:16
// Ошибка в модуле после многострочной строки: файл модуля и настоящая строка в нём
use
|> multiline_lib

[i32]main()
|   echo(txt.banner())
|   return 0
