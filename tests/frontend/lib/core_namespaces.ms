// expect-output: ok
use
|> mono.tests
|> mono.core.fs
|> mono.core.strings
|> mono.core.parse

[string]normalize(string: text) @pure
|   return strings.lower(strings.trim(text))

[i32]main()
|   assert_eq(normalize(" AbC "), "abc")
|   assert_eq(strings.upper("abc"), "ABC")
|   assert_eq(strings.concat("a", "b"), "ab")
|   assert_eq(strings.substr("abcd", 1, 2), "bc")
|   assert_eq(strings.indexOf("abc", "bc"), 1)
|   assert_eq(strings.indexOf("abc", "x"), -1)
|   assert_eq(strings.indexOf("abc", ""), 0)
|   assert_eq(strings.indexOf("ababa", "ba"), 1)
|   assert_eq(strings.indexOf("ёж!", "!"), 4)
|   assert(strings.startsWith("abc", "ab"))
|   assert(strings.endsWith("abc", "bc"))
|   assert(strings.endsWith("abc", ""))
|   assert_eq(strings.endsWith("abc", "ab"), false)
|   assert_eq(strings.endsWith("ab", "abc"), false)
|   assert_eq(strings.count("abab", "ab"), 2)
|   assert(strings.isNumeric("123"))
|   assert(strings.isSpace(" "))
|   assert_eq(strings.reverse("abc"), "cba")
|   assert_eq(cstr(strings.toArray("abc")), "abc")
|   array<string> parts = strings.split("a,b", ",")
|   assert_eq(parts[1], "b")
|   assert_eq(parse.int32("-42")? else 0, -42)
|   assert_eq(parse.int32("x").code, 1)
|   assert_eq(parse.int32("2147483648").code, 2)
|   result<string> missing = fs.readFile("/tmp/ms_test_no_such_dir/x.txt")
|   assert_eq(missing.code, 3)
|   assert_eq(upper("old"), strings.upper("old"))
|   echo("ok")
|   return 0
