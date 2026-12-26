// expect-output: ok
// Строковые функции не зовут C, поэтому чистый код с ними проходит с пустым @effects()
use
|> mono.tests
|> mono.core.strings

[i32]all(string: text) @pure @effects()
|   i32 n = len(strings.substr(text, 1, 2)) + strings.indexOf(text, "b") + strings.count(text, "b")
|   if strings.startsWith(text, "a") and strings.endsWith(text, "c"): n += 100
|   return n + len(strings.split(strings.trim(text), ",")) + len(strings.toArray(text))

[string]join(string: a, string: b) @effects(state.mutate)
|   StringBuilder sb = StringBuilder(a)
|   sb.append(b)
|   return sb.build()

[i32]main()
|   assert_eq(all("abc"), 108)
|   assert_eq(join("ab", "cd"), "abcd")
|
|   assert_eq(strings.indexOf("", ""), 0)
|   assert_eq(strings.indexOf("", "a"), -1)
|   assert_eq(strings.indexOf("ab", "abc"), -1)
|   assert_eq(strings.indexOf("aab", "ab"), 1)       // первая буква совпала раньше самой подстроки
|   assert_eq(strings.indexOf("abc", "c"), 2)
|   assert_eq(strings.indexOf("привет", "вет"), 6)
|   assert_eq(strings.startsWith("a", ""), true)
|   assert_eq(strings.startsWith("a", "ab"), false)
|   assert_eq(strings.endsWith("a", ""), true)
|   assert_eq(strings.endsWith("a", "ba"), false)
|   assert_eq(strings.endsWith("cab", "ab"), true)
|   assert_eq(strings.count("aaaaa", "aa"), 2)
|   assert_eq(strings.count("abc", ""), 4)
|   assert_eq(strings.count("", "a"), 0)
|
|   array<string> parts = strings.split(",a,,b,", ",")
|   assert_eq(len(parts), 5)
|   assert_eq(parts[0] + "|" + parts[1] + "|" + parts[2] + "|" + parts[3] + "|" + parts[4], "|a||b|")
|   assert_eq(len(strings.split("", ",")), 1)
|   assert_eq(strings.split("a--b", "--")[1], "b")
|   echo("ok")
|   return 0
