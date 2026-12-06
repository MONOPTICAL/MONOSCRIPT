// Вспомогательный модуль для multiline_in_module: многострочная строка, потом ошибка типа на строке 9
[namespace]txt
|   [string]banner()
|   |   string b =
|   |   |   \\== hi ==
|   |   |   \\line2
|   |   return b
|   [i32]broken()
|   |   return "x"
