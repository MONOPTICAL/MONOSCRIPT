// Часть условия верификатору не понятна (длина строки внутри массива), но остальное он обязан учесть
use mono.core.strings

[i32]orReturn(string: text)
|   array<string> parts = strings.split(text, ".")
|   if len(parts) != 2 or len(parts[1]) != 2: return 0
|   return len(parts[0]) + len(parts[1])

[i32]andInside(string: text)
|   array<string> parts = strings.split(text, ".")
|   if strings.startsWith(text, "1") and len(parts) == 2: return len(parts[1])
|   return 0

[i32]negated(string: text)
|   array<string> parts = strings.split(text, ".")
|   if !(len(parts) == 2 and parts[1] == "x"): return 0
|   return len(parts[1])

[i32]inLoop(array<string>: words)
|   i32 i = 0
|   while i >= 0 and i < len(words) and words[i] != "stop"
|   |   i += len(words[i])
|   return i

[i32]main()
|   return orReturn("12.34") + andInside("1234.5") + negated("a.x") + inLoop(["a", "stop"]) - 7
