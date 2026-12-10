// expect-error: multiline_string_indent.ms:6:13
// Все строки многострочного литерала на одном отступе: подчёркивается кусок вместе с \\
[i32]main()
|   string s =
|   |   \\one
|   |   |   \\two
|   return 0
