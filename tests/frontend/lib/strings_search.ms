// expect-output: ok
// Поиск подстроки: обычный проход и KMP, на который он переключается, дают тот же ответ,
// что и сравнение в лоб. Проверки в конце с квадратичным поиском шли бы очень долго
use
|> mono.tests
|> mono.core.strings

[i32]slow(string: text, string: part)
|   for i in range(len(text) - len(part) + 1)
|   |   if strings.substr(text, i, len(part)) == part: return i
|   return -1

[string]times(string: part, i32: n)
|   StringBuilder sb = StringBuilder()
|   for i in range(n)
|   |   sb.append(part)
|   return sb.build()

[string]noise(i32: seed, i32: size, i32: letters)
|   StringBuilder sb = StringBuilder()
|   i64 x = seed->i64
|   for i in range(size)
|   |   x = (x * 1103515245 + 12345) % 2147483648
|   |   sb.append(('a'->i32 + ((x / 65536) % letters)->i32)->char)
|   return sb.build()

[i32]main()
|   for r in range(1500)
|   |   string part = noise(r * 7 + 3, 1 + r % 9, 1 + r % 3)
|   |   string text = noise(r, r % 60, 1 + r % 3)
|   |   assert_eq(strings.indexOf(text, part), slow(text, part))
|   |   // Стена из a и иголка с длинным общим началом: счётчик заставляет перейти на KMP
|   |   string needle = times("a", 30) + part + "a"
|   |   string wall = times("a", 80) + text + part + needle + text
|   |   assert_eq(strings.indexOf(wall, needle), slow(wall, needle))
|
|   string wall = times("a", 400000)
|   string half = times("a", 100000)
|   assert_eq(strings.indexOf(wall, half + "b" + half), -1)
|   assert_eq(strings.indexOf(wall + "b" + half, half + "b" + half), 300000)
|   assert_eq(strings.count(wall, half + "b" + half), 0)
|   assert_eq(len(strings.split(wall + "b" + wall, half + "b" + half)), 2)
|   echo("ok")
|   return 0
