// ошибка
use mono.core.strings
[i32]main()
|   string s = "abc"
|   for i in range(2)
|   |   s = strings.substr(s, 0, 1)
|   return s[1]->i32
