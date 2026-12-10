// Строковые функции берут длину из заголовка строки; граничные случаи и count за один проход
// expect-output: 3 0 1 3 2
// expect-output: true false true false true
// expect-output: true false true false
// expect-output: [bc] [] [abc]
// expect-output: [cba] [] [abc] [ABC] [x y]
// expect-output: 3 [a] [] [b]
// expect-output: 4
// expect-output: 200000
[i32]main()
|   echo("" + count("aaa", "a") + " " + count("abc", "x") + " " + count("", "") + " " + count("ab", "") + " " + count("aaaa", "aa"))
|   echo("" + startsWith("abc", "ab") + " " + startsWith("ab", "abc") + " " + startsWith("abc", "") + " " + startsWith("", "a") + " " + startsWith("abc", "abc"))
|   echo("" + endsWith("abc", "bc") + " " + endsWith("bc", "abc") + " " + endsWith("abc", "") + " " + endsWith("abc", "ab"))
|   echo("[" + substr("abc", 1, 2) + "] [" + substr("abc", 3, 0) + "] [" + substr("abc", 0, 3) + "]")
|   echo("[" + reverse("abc") + "] [" + reverse("") + "] [" + lower("AbC") + "] [" + upper("abc") + "] [" + strim("  x y \t\n") + "]")
|   array<string> parts = split("a,,b", ",")
|   echo("" + len(parts) + " [" + parts[0] + "] [" + parts[1] + "] [" + parts[2] + "]")
|   echo("" + len(toArray("abcd")))
|
|   array<char> cs = []
|   for i in range(200000)
|   |   push(cs, 'a')
|   echo("" + count(cstr(cs), "a"))
|   return 0
