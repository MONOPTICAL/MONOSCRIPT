// expect-runtime-error: requires failed in substr at line 5
// В сообщении имя такое, как в программе, без внутренней метки
// Ожидание с номером строки ловит и имя, и место
[i32]substr(i32: x)
|   requires x > 0
|   return x

[i32]main()
|   return substr(len(""))
